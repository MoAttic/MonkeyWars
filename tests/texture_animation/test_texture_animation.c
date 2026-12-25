/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The animated textures of weapons and effects, from the game's own draw calls to the rendered pass: which frame shows at
 * which game frame, and which colour its black and its white texel take. The Razor Wind, sprites and ribbons with an
 * intensity texture run from their env colour to their prim colour. A mask is black. */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MANAGER.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/RIBBON_SHAPES.H"
#include "TEXTURE/TEXTURE_KEY.H"
#include "assets/tests/pack_fixture.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_threads.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "test_check.h"
#include "test_combiner.h"

extern void Geometry_DrawIntensityMask(void *matrix, s32 pass, u32 alpha);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void Weapon_DrawWeaponLookupModel(struct LevelActor *, struct Dest *, struct ActorRenderSettings *);
extern void Particle_DrawSprite(Shared_Particle *, GameplayCamera *);
extern void Fx_DrawTexturedRibbon(RibbonWorld *, ItemMenuRenderNode *, GameplayCamera *);
extern void Fx_DrawColoredRibbon(RibbonWorld *, ItemMenuRenderNode *, GameplayCamera *);
extern void Geometry_BeginModelBatch(void);
extern void Geometry_FlushModelBatch(void);
extern void Effect_Begin(void);
extern void Effect_SetVertexColor(bool);
extern u32 g_gameLoopFrameCount;
extern char g_resourceRecencyList[];
extern void List_InitializeIntrusive(void *, s32, s32);
extern void List_PrependIntrusive(void *, void *);

enum { BLADE_KEY = 0x4321, BLADE_MODEL = 5, FRAMES = 3, TICKS = 2, TARGET = 64, RAZOR_WIND = 1, SHOTGUN = 4 };

/** One unshaded triangle of a two colour material with three images, red over dark red, as the cartridge builds them. */
static const char blade_json[] =
    "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":44}],"
    "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],"
    "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
    "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"SCALAR\"}],"
    "\"images\":[{\"uri\":\"blade/0.png\"}],\"textures\":[{\"source\":0}],"
    "\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},\"doubleSided\":true,"
    "\"extras\":{\"blend_mode\":1,\"prim\":[255,40,20,255],\"env\":[60,0,0,0],\"frame_ticks\":2,"
    "\"variations\":[\"blade/0.png\",\"blade/1.png\",\"blade/2.png\"]}}],"
    "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1,\"material\":0,"
    "\"extras\":{\"bone\":0,\"flags\":1282}}]}]}";

static const float black[4] = {0, 0, 0, 1}, white[4] = {1, 1, 1, 1}, half_clear[4] = {1, 1, 1, 0.5f};

static uint32_t size_w, size_h;
static bool fake_size_set(uint32_t w, uint32_t h) { size_w = w, size_h = h; return true; }
static bool fake_size(uint32_t *w, uint32_t *h) { *w = size_w, *h = size_h; return true; }
static bool fake_resources(const R_Mesh *resources, size_t keep) { (void)resources, (void)keep; return true; }
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }
static bool fake_present(void) { return true; }
static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) { (void)rgb, (void)w, (void)h; return false; }
static void fake_capture_free(unsigned char *rgb) { (void)rgb; }

/** Gives image n of the blade a texel whose red is n. */
static int image_load(void *user, const char *path, Pack_Image *out)
{
    (void)user;
    *out = (Pack_Image){.width = 1, .height = 1, .rgba = malloc(4)};
    memset(out->rgba, 255, 4);
    out->rgba[0] = (uint8_t)(path[strlen("blade/")] - '0');
    return MOTECH_OK;
}

static void image_release(void *user, Pack_Image *image)
{
    (void)user;
    free(image->rgba);
}

/** A texture resource as the cache holds one: info, three frames of one CI4 texel, one palette of sixteen colours. */
typedef struct TexturePack {
    s32 head[5];
    u8 info[8];
    s32 frames[5];
    u8 texels[FRAMES][4];
    s32 palettes[3];
    u8 colours[32];
} TexturePack;

static TexturePack textures[2]; /* the intensity texture, format 3, and the coloured one, format 1 */
static struct CMemEntry texture_entries[2];
static struct CMemEntry *requested;

/** Stands in for the cache: every effect draws the texture the test chose. */
s32 **Textload_RequestTextureVariation(s32 *resource, s32 variation)
{
    (void)resource, (void)variation;
    requested->references++;
    return (s32 **)requested;
}

void **Textload_RequestTextureVariationSync(s32 *resource, s32 variation)
{
    return (void **)Textload_RequestTextureVariation(resource, variation);
}

/** Fills a texture and writes the image of each of its frames into the pack, whose red is the frame plus a base. */
static void texture_fill(int which, u8 format, u8 red, const char *root)
{
    TexturePack *t = &textures[which];
    *t = (TexturePack){.head = {3, offsetof(TexturePack, info), offsetof(TexturePack, frames),
                                offsetof(TexturePack, palettes), sizeof *t},
                       .info = {format, 1},
                       .frames = {FRAMES, 20, 24, 28, 32},
                       .palettes = {1, 12, 44}};
    for (int i = 0; i < 32; ++i)
        t->colours[i] = (u8)(which * 64 + i);
    for (int i = 0; i < FRAMES; ++i) {
        u8 file[256];
        char path[80];
        const u8 scan[5] = {0, (u8)(red + i), 255, 255, 255};
        t->texels[i][0] = (u8)(16 * (i + 1));
        snprintf(path, sizeof path, "textures/world/%016llx_%016llx.png",
                 (unsigned long long)Texture_FrameKey(t->info, t->texels[i], 4),
                 (unsigned long long)Texture_PaletteKey(t->colours, sizeof t->colours));
        fx_write(root, "base", path, file, fx_png(file, 1, 1, 8, 6, 0, nullptr, 0, scan, sizeof scan));
    }
    texture_entries[which] = (struct CMemEntry){.resource = t, .references = 1};
}

static R_FramePacket packet;

static void frame_open(void) { Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens"); }

/** Closes the frame and gives its pass. */
static const R_Pass *frame_close(size_t passes, const char *what)
{
    R_FramePacketFree(&packet);
    packet = (R_FramePacket){0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == passes, what);
    return passes ? &packet.list.passes[passes - 1] : nullptr;
}

/* Draws of one view join into one pass, where each draw unlike the one before it keeps a batch of its own. */
static const R_Material *batch_material(const R_Pass *pass, size_t batch)
{
    Test_Check(batch < pass->mesh.batch_count, "the pass has the batch");
    return &pass->mesh.materials[pass->mesh.batches[batch].material_index];
}

static const R_DrawState *batch_state(const R_Pass *pass, size_t batch)
{
    Test_Check(batch < pass->mesh.batch_count, "the pass has the batch");
    return &pass->draw_states[pass->mesh.batches[batch].draw_state_index];
}

/** Gives the number of the frame a batch of a pass shows. */
static int shown_in(const R_Pass *pass, size_t batch)
{
    const R_Material *material = batch_material(pass, batch);
    Test_Check(material->texture_index < pass->mesh.texture_count, "the batch has a texture");
    Test_Check(material->filter == R_FILTER_LINEAR, "every animated texture is filtered");
    return pass->mesh.textures[material->texture_index].rgba8[0];
}

/** Gives the number of the frame a pass of one batch shows. */
static int shown(const R_Pass *pass) { return shown_in(pass, 0); }

static uint8_t block[GEOMETRY_MODEL_BLOCK_BYTES];
static struct CMemEntry blade = {.resource = block};
static PackedMatrixWords placement;

/** Draws the weapon in hand through the game's own weapon draw at a game frame. */
static const R_Pass *weapon_draw(s16 weapon, s32 spin_frame, u32 frame)
{
    static SharedPlayer player;
    static LevelActor arms;
    static struct Dest state;
    static GameplayCamera view;
    static Lookup lookup;
    memset(&player, 0, sizeof player);
    player.view = &view;
    player.selectedWeapon = weapon;
    player.spinFrame = spin_frame;
    arms.behavior.animation = &player;
    arms.animationMatrices = &placement;
    state.fireEnabled = 1;
    lookup.value = &blade;
    g_gameLoopFrameCount = frame;
    frame_open();
    Weapon_DrawWeaponLookupModel(&arms, &state, (struct ActorRenderSettings *)&lookup);
    return frame_close(1, "the weapon in hand is one pass");
}

/** The red texture of the Razor Wind plays by the game clock and keeps its two colours. */
static void check_weapon(void)
{
    for (u32 frame = 0; frame < 4 * FRAMES * TICKS; ++frame)
        Test_Check(shown(weapon_draw(RAZOR_WIND, -1, frame)) == (int)(frame / TICKS % FRAMES),
                   "the Razor Wind shows the next image every two game frames");
    for (s32 spin = 0; spin < 8; ++spin)
        Test_Check(shown(weapon_draw(RAZOR_WIND, spin, 1)) == spin % FRAMES, "a turning barrel names the image");
    Test_Check(shown(weapon_draw(SHOTGUN, 2, 2 * TICKS + TICKS)) == 0, "any other weapon ignores the barrel frame");

    const R_DrawState *ds = &weapon_draw(RAZOR_WIND, -1, 0)->draw_states[0];
    Test_Check(combiner_shows(ds, white, white, (const float[4]){255, 40, 20, 255}), "a white texel is the bright red");
    Test_Check(combiner_shows(ds, black, white, (const float[4]){60, 0, 0, 255}), "a black texel is the dark red");
    Test_Check(combiner_shows(ds, half_clear, white, (const float[4]){255, 40, 20, 127.5f}), "the texel gives the alpha");
    Test_Check(ds->blend_mode == R_BLEND_ALPHA, "the blade blends");
}

/** A level prop draw welds its corners to the level lattice, at once or queued. Any other draw keeps the placement. */
static void check_level_weld(void)
{
    const float shifted[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0.2f, 0, 0, 1};
    static PackedMatrixWords off;
    Graphu64_ConvertMatrixToFixed((void *)shifted, &off);

    frame_open();
    Geometry_DrawModelResource((void **)&blade, &off, 0, nullptr, nullptr, 0);
    const float kept = frame_close(1, "a model draw is one pass")->mesh.vertices[0].position[0];
    Test_Check(kept > 0.19f && kept < 0.21f, "a model draw keeps the corner where the placement puts it");

    frame_open();
    Geometry_DrawLevelModel((void **)&blade, &off, nullptr, 0);
    Test_Check(frame_close(1, "a level draw is one pass")->mesh.vertices[0].position[0] == 0.0f,
               "a level draw welds the corner to the lattice");

    frame_open();
    Geometry_BeginModelBatch();
    Geometry_QueueLevelModel((void **)&blade, &off, nullptr, 0);
    Geometry_FlushModelBatch();
    Test_Check(frame_close(1, "a queued level draw is one pass")->mesh.vertices[0].position[0] == 0.0f,
               "a queued level draw welds the corner too");
}

/** A flickering draw shows a random image on the first game frame of a step and the counted one after it. */
static void check_flicker(void)
{
    enum { STEPS = 240 };
    int random[FRAMES] = {0}, unlike = 0;
    for (u32 step = 1; step <= STEPS; ++step)
        for (u32 tick = 0; tick < TICKS; ++tick) {
            g_gameLoopFrameCount = step * TICKS + tick;
            frame_open();
            Geometry_DrawModelResource((void **)&blade, &placement, 0, nullptr, nullptr, GEOMETRY_VARIATION_FLICKER);
            Geometry_DrawModelResource((void **)&blade, &placement, 0, nullptr, nullptr, GEOMETRY_VARIATION_FLICKER);
            const R_Pass *pass = frame_close(1, "two draws of one view are one pass");
            /* unlike images would keep two batches */
            Test_Check(pass->mesh.batch_count == 1 && pass->mesh.batches[0].index_count == 6 &&
                           pass->mesh.vertex_count == 6,
                       "every draw of one game frame flickers alike");
            const int image = shown(pass);
            Test_Check(image >= 0 && image < FRAMES, "a flicker shows an image of the material");
            if (tick != 0) {
                Test_Check(image == (int)(step % FRAMES), "a later game frame of a step shows the counted image");
                continue;
            }
            random[image]++;
            unlike += image != (int)(step % FRAMES);
        }
    Test_Check(random[0] > STEPS / 6 && random[1] > STEPS / 6 && random[2] > STEPS / 6 && unlike > STEPS / 3,
               "the first game frame of a step shows any image");
}

/** The pack section an effect reads its colour and fade records from. */
static struct {
    s32 head[3];
    struct Shared_ParticleColors colors;
    struct Shared_ParticleFade fade;
} effects;

/** Draws one sprite at an animation frame. */
static const R_Pass *sprite_draw(int texture, f32 frame, f32 time)
{
    static EffectEntry entry;
    static GameplayCamera view;
    static Shared_Particle particle;
    requested = &texture_entries[texture];
    entry = (EffectEntry){.alphaMode = 2, .colorRef = 0,
                          .generalRef = offsetof(typeof(effects), fade) - offsetof(typeof(effects), colors)};
    memset(&particle, 0, sizeof particle);
    particle.desc = &entry;
    particle.flags = 0x100000; /* its matrix stands */
    particle.life = 10;
    particle.time = time;
    particle.frame = frame;
    particle.opacity = 255;
    memcpy(particle.prim, (const u8[3]){200, 100, 0}, 3);
    memcpy(particle.env, (const u8[3]){100, 0, 0}, 3);
    for (int i = 0; i < 2; ++i)
        particle.mtx[i] = placement;
    for (int i = 0; i < 4; ++i)
        view.worldToView[i * 5] = 1.0f;
    frame_open();
    Particle_DrawSprite(&particle, &view);
    return frame_close(1, "a sprite is one pass");
}

static void check_sprite(void)
{
    effects.head[0] = 1;
    effects.head[1] = offsetof(typeof(effects), colors);
    effects.head[2] = sizeof effects;
    memcpy(effects.colors.prim, (const u8[3]){100, 200, 0}, 3);
    memcpy(effects.colors.env, (const u8[3]){0, 0, 100}, 3);
    effects.fade.fadeIn = effects.fade.fadeOut = -1;
    g_world.batchSlotPool.resource = &effects;
    g_gameSession.players[0].active.count = 1;
    for (int frame = 0; frame < 7; ++frame) {
        Test_Check(shown(sprite_draw(0, (f32)frame, 0.0f)) == 10 + frame % FRAMES, "a sprite loops through its frames");
        Test_Check(shown(sprite_draw(1, (f32)frame, 0.0f)) == 20 + frame % FRAMES, "a coloured sprite does the same");
    }
    /* an opacity of 255 is 254 of 255, once and not squared */
    const R_DrawState *ds = &sprite_draw(0, 0.0f, 0.0f)->draw_states[0];
    Test_Check(combiner_shows(ds, white, white, (const float[4]){200, 100, 0, 254}), "a white texel is the prim colour");
    Test_Check(combiner_shows(ds, black, white, (const float[4]){100, 0, 0, 254}), "a black texel is the env colour");
    ds = &sprite_draw(0, 0.0f, 5.0f)->draw_states[0];
    Test_Check(combiner_shows(ds, white, white, (const float[4]){150, 150, 0, 254}) &&
                   combiner_shows(ds, black, white, (const float[4]){50, 0, 50, 254}),
               "both colours move toward the colours of the effect over its life");
    const float texel[4] = {0.2f, 0.4f, 0.6f, 1.0f};
    const R_Pass *pass = sprite_draw(1, 0.0f, 0.0f);
    Test_Check(combiner_shows(&pass->draw_states[0], texel, pass->mesh.vertices[0].color, (const float[4]){51, 102, 153, 254}),
               "a coloured sprite keeps the colours of its texture");
}

static RibbonWorld ribbons;
static struct {
    struct CROMSwoosh_t track;
    struct Blend second;
} swoosh;

/** Draws a ribbon of one segment. */
static void ribbon_draw(int texture, f32 total, bool textured)
{
    static const RibbonCorner corners[2] = {{{0, 0, 0}}, {{0, 4, 0}}};
    static RibbonSegment segments[2];
    static GameplayCamera view;
    ItemMenuRenderNode node = {.node = &swoosh.track, .first = (void *)corners, .second = (void *)corners,
                               .value = 100.0f, .total = total, .cachedFrame = -1, .vertices = &segments[1],
                               .tail = &segments[0], .vertexCount = 2, .length = 10.0f};
    requested = &texture_entries[texture];
    for (int i = 0; i < 2; ++i) {
        segments[i] = (RibbonSegment){.value = 1.0f, .phase = 0.5f};
        memcpy(segments[i].matrices[0], &placement, sizeof segments[i].matrices[0]);
        memcpy(segments[i].matrices[1], &placement, sizeof segments[i].matrices[1]);
    }
    segments[0].prev = &segments[1];
    segments[1].next = &segments[0];
    ribbons.vertexPool.remaining = 300;
    ribbons.vertexPool.next = ribbons.vertexPool.vertices[0];
    if (textured)
        Fx_DrawTexturedRibbon(&ribbons, &node, &view);
    else
        Fx_DrawColoredRibbon(&ribbons, &node, &view);
}

/** Begins the effect state as the ribbon pass of a view does, once for all its ribbons. */
static void ribbons_open(void)
{
    frame_open();
    Effect_Begin();
    Effect_SetVertexColor(true);
}

static void check_ribbon(void)
{
    const float shade[4] = {0.2f, 0.4f, 0.6f, 0.5f};
    swoosh.track = (struct CROMSwoosh_t){.span = 1.0f, .total = 1.0f, .prim = {255, 30, 10}, .env = {80, 0, 0},
                                         .textureScale = 2, .scaleS = 1, .scaleT = 1, .count = 2};
    ((AnimationFrameDefinition *)&swoosh.track)->mode = 2;
    for (int frame = 0; frame < 5; ++frame) {
        ribbons_open();
        ribbon_draw(0, (f32)frame, true);
        Test_Check(shown(frame_close(1, "a ribbon is one pass")) == 10 + frame % FRAMES, "a ribbon loops through its frames");
    }
    const R_DrawState *ds = &packet.list.passes[0].draw_states[0];
    Test_Check(combiner_shows(ds, white, shade, (const float[4]){255, 30, 10, 127.5f}), "a white texel is the prim colour");
    Test_Check(combiner_shows(ds, black, shade, (const float[4]){80, 0, 0, 127.5f}),
               "a black texel is the env colour, and the vertices only fade the ribbon");

    ribbons_open();
    ribbon_draw(0, 0.0f, true);
    ribbon_draw(1, 1.0f, true);
    const R_Pass *pass = frame_close(1, "two ribbons are one pass");
    Test_Check(pass->mesh.batch_count == 2 && shown_in(pass, 0) == 10, "each ribbon keeps its own batch");
    Test_Check(shown_in(pass, 1) == 21 &&
                   combiner_shows(batch_state(pass, 1), white, shade, (const float[4]){51, 102, 153, 127.5f}),
               "a coloured texture after a two colour one takes its vertex colours and no colour of the first");
    ribbons_open();
    ribbon_draw(0, 0.0f, true);
    ribbon_draw(0, 0.0f, false);
    pass = frame_close(1, "a textured and a plain ribbon are one pass");
    Test_Check(pass->mesh.batch_count == 2 && shown_in(pass, 0) == 10, "the textured ribbon keeps its own batch");
    Test_Check(batch_material(pass, 1)->texture_index == R_TEXTURE_NONE &&
                   combiner_shows(batch_state(pass, 1), white, shade, (const float[4]){51, 102, 153, 127.5f}),
               "a ribbon with no texture after a textured one shows its vertex colours alone");
}

/** The shadow mask is black, and its alpha is the texel by the alpha of the draw. */
static void check_mask(void)
{
    frame_open();
    Geometry_DrawIntensityMask(&placement, 1, 100);
    const R_Pass *pass = frame_close(1, "a mask is one pass");
    Test_Check(combiner_shows(&pass->draw_states[0], white, pass->mesh.vertices[0].color, (const float[4]){0, 0, 0, 100}) &&
                   combiner_shows(&pass->draw_states[0], half_clear, pass->mesh.vertices[0].color,
                                  (const float[4]){0, 0, 0, 50}),
               "a shadow mask darkens by its texel and never paints it");
}

int main(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    static uint8_t file[4096];
    uint8_t bin[44] = {0};
    const float corners[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint16_t indices[3] = {0, 1, 2};
    memcpy(bin, corners, sizeof corners);
    memcpy(bin + 36, indices, sizeof indices);
    fx_write(root, "base", "models/0005.glb", file, fx_glb(file, blade_json, bin, sizeof bin));
    texture_fill(0, 3, 10, root);
    texture_fill(1, 1, 20, root);
    MoTechVfs *vfs = fx_mount(root, nullptr);

    const R_HostSys sys = {.present = fake_present, .capture_to_memory = fake_capture, .free_capture = fake_capture_free,
                           .render_target_size = fake_size, .update_resources = fake_resources, .render = fake_render,
                           .set_render_size = fake_size_set};
    Com_RngReseed(7);
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    Test_Check(R_ModelBindImages(&(R_ModelImageSource){image_load, image_release, nullptr}) == MOTECH_OK, "images bind");
    Test_Check(Com_ThreadsStart(&(Com_ThreadingSettings){.worker_threads = 0}), "the job pool starts");
    Geometry_ModelsBind(vfs);
    Geometry_ModelKeyRegister(BLADE_KEY, BLADE_MODEL);
    Geometry_ModelLoad(BLADE_KEY);
    Geometry_ModelBlockWrite(block, BLADE_KEY);
    /* a draw moves the entry it locks to the head of the recency list */
    List_InitializeIntrusive(g_resourceRecencyList, offsetof(struct CMemEntry, next), offsetof(struct CMemEntry, key));
    List_PrependIntrusive(g_resourceRecencyList, &blade);
    List_PrependIntrusive(g_resourceRecencyList, &texture_entries[0]);
    List_PrependIntrusive(g_resourceRecencyList, &texture_entries[1]);
    float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Test_Check(R_ViewSet(0, identity, identity) == MOTECH_OK, "a view is set");
    Graphu64_ConvertMatrixToFixed(identity, &placement);

    check_weapon();
    check_level_weld();
    check_flicker();
    check_sprite();
    check_ribbon();
    check_mask();

    R_FramePacketFree(&packet);
    Geometry_ModelsRelease();
    R_ModelShutdown();
    R_PluginShutdown();
    Com_ThreadsShutdown();
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return 0;
}
