/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The renderer of the dedicated server. It accepts every call the game makes while it
 * builds a frame and draws nothing. The game stops on a refusal, so a well formed call always
 * succeeds and every handle it gets is valid. Nothing here owns a texture, a mesh or a device.
 */
#include <string.h>

#include "assets/pack_light.h"
#include "motech/plugin.h"
#include "motech/render.h"
#include "motech/status.h"
#include "renderer/r_decals.h"
#include "renderer/r_draw.h"
#include "renderer/r_fog_range.h"
#include "renderer/r_font.h"
#include "renderer/r_framequeue.h"
#include "renderer/r_hud.h"
#include "renderer/r_interp.h"
#include "renderer/r_lava_lights.h"
#include "renderer/r_level_light.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_particle_lights.h"
#include "renderer/r_plugin.h"
#include "renderer/r_prop_glow.h"
#include "renderer/r_prop_lights.h"
#include "renderer/r_rig.h"
#include "renderer/r_shots.h"
#include "renderer/r_smoke.h"
#include "renderer/r_world.h"

/** The one handle every registration gets. It is no sentinel of a texture, a material or a model.
 */
enum { NULL_HANDLE = 1 };

/** A lamp and a light profile that shine nothing. */
static const R_Shot dark_shot;
static const R_WorldLightProfile dark_profile;

/** The masks of effects that never show. */
static const uint8_t smoke_mask[R_SMOKE_MASK_SIZE * R_SMOKE_MASK_SIZE];
static const uint8_t glow_mask[R_GLOW_MASK_SIZE * R_GLOW_MASK_SIZE];

/**
 * Begins a frame of the plugin table.
 *
 * @param self Not read.
 * @param width Width of the frame.
 * @param height Height of the frame.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for an empty frame.
 */
static int api_begin_frame(void *self, uint32_t width, uint32_t height) {
    (void)self;
    return R_FrameBegin(width, height);
}

/**
 * Takes a clear.
 *
 * @param self Not read.
 * @param color Not read.
 * @return MOTECH_OK.
 */
static int api_clear(void *self, MoTechColor color) {
    (void)self;
    (void)color;
    return MOTECH_OK;
}

/**
 * Takes a viewport.
 *
 * @param self Not read.
 * @param viewport Not read.
 * @return MOTECH_OK.
 */
static int api_set_viewport(void *self, MoTechViewport viewport) {
    (void)self;
    (void)viewport;
    return MOTECH_OK;
}

/**
 * Takes a camera.
 *
 * @param self Not read.
 * @param camera Not read.
 * @return MOTECH_OK.
 */
static int api_set_camera(void *self, const MoTechCamera *camera) {
    (void)self;
    (void)camera;
    return MOTECH_OK;
}

/**
 * Takes a quad.
 *
 * @param self Not read.
 * @param quad Not read.
 * @return MOTECH_OK.
 */
static int api_draw_quad(void *self, const MoTechQuad *quad) {
    (void)self;
    (void)quad;
    return MOTECH_OK;
}

/**
 * Takes a nine slice panel.
 *
 * @param self Not read.
 * @param slice Not read.
 * @return MOTECH_OK.
 */
static int api_draw_9slice(void *self, const MoTech9Slice *slice) {
    (void)self;
    (void)slice;
    return MOTECH_OK;
}

/**
 * Takes a mesh.
 *
 * @param self Not read.
 * @param mesh Not read.
 * @return MOTECH_OK.
 */
static int api_draw_mesh(void *self, const MoTechMesh *mesh) {
    (void)self;
    (void)mesh;
    return MOTECH_OK;
}

/**
 * Ends a frame, which shows nowhere.
 *
 * @param self Not read.
 * @return MOTECH_OK.
 */
static int api_end_frame(void *self) {
    (void)self;
    return MOTECH_OK;
}

/**
 * Refuses to copy a picture, since no frame is ever drawn.
 *
 * @param self Not read.
 * @param out Not written.
 * @param capacity Not read.
 * @param width Not written.
 * @param height Not written.
 * @return MOTECH_ERR_INVALID, the answer of a renderer without a finished frame.
 */
static int api_readback(void *self, uint8_t *out, size_t capacity, uint32_t *width,
                        uint32_t *height) {
    (void)self;
    (void)out;
    (void)capacity;
    (void)width;
    (void)height;
    return MOTECH_ERR_INVALID;
}

static const MoTechRendererApi null_api = {
    .begin_frame = api_begin_frame,
    .clear = api_clear,
    .set_viewport = api_set_viewport,
    .set_camera = api_set_camera,
    .draw_quad = api_draw_quad,
    .draw_9slice = api_draw_9slice,
    .draw_mesh = api_draw_mesh,
    .end_frame = api_end_frame,
    .readback_rgba = api_readback,
};

/**
 * Describes the null renderer to the engine.
 *
 * @return The descriptor for motech_engine_register_plugin.
 */
MoTechPluginInfo R_Plugin(void) {
    return (MoTechPluginInfo){.table = MOTECH_TABLE_HEADER(MoTechPluginInfo),
                              .kind = MOTECH_PLUGIN_RENDERER,
                              .api_size = sizeof null_api,
                              .name = "monkeywars.renderer.null",
                              .api = &null_api};
}

/**
 * Gives the table of the null renderer.
 *
 * @return The table, never null.
 */
const MoTechRendererApi *R_RendererApi(void) {
    return &null_api;
}

/**
 * Begins a frame that nobody sees.
 *
 * @param width Width of the frame.
 * @param height Height of the frame.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for an empty frame.
 */
int R_FrameBegin(uint32_t width, uint32_t height) {
    return width && height ? MOTECH_OK : MOTECH_ERR_INVALID;
}

/**
 * Refuses to repeat a frame, since none is kept.
 *
 * @param width Not read.
 * @param height Not read.
 * @return MOTECH_ERR_UNSUPPORTED.
 */
int R_FrameReplay(uint32_t width, uint32_t height) {
    (void)width;
    (void)height;
    return MOTECH_ERR_UNSUPPORTED;
}

/**
 * Tells that no frame can be repeated.
 *
 * @return False.
 */
bool R_FrameReplayable(void) {
    return false;
}

/**
 * Takes the late turn of a view.
 *
 * @param player Not read.
 * @param yaw Not read.
 * @param pitch Not read.
 * @return MOTECH_OK.
 */
int R_FrameLatch(int player, double yaw, double pitch) {
    (void)player;
    (void)yaw;
    (void)pitch;
    return MOTECH_OK;
}

/**
 * Ends a frame with an empty packet.
 *
 * @param packet Receives the empty packet.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID without a packet.
 */
int R_FrameEnd(R_FramePacket *packet) {
    if (!packet)
        return MOTECH_ERR_INVALID;
    *packet = (R_FramePacket){0};
    return MOTECH_OK;
}

/**
 * Takes the mark of a frame that no picture shows.
 *
 * @return MOTECH_OK.
 */
int R_FrameUnseen(void) { return MOTECH_OK; }

/**
 * Drops a frame, which holds nothing here.
 *
 * @return MOTECH_OK.
 */
int R_FrameDrop(void) { return MOTECH_OK; }

/**
 * Releases a packet, which holds no storage here.
 *
 * @param packet The packet, may be null.
 */
void R_FramePacketFree(R_FramePacket *packet) {
    if (packet)
        *packet = (R_FramePacket){0};
}

/**
 * Takes the texels of a picture and keeps none of them.
 *
 * @param width Width in texels.
 * @param height Height in texels.
 * @param rgba8 The texels.
 * @return The one handle, or R_TEXTURE_NONE for a picture with no texels.
 */
R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    return width && height && rgba8 ? NULL_HANDLE : R_TEXTURE_NONE;
}

/**
 * Tells that no texture is kept here, so the level load reads no picture for a match.
 *
 * @return false.
 */
bool R_TexturesKept(void) {
    return false;
}

/**
 * Describes a material over a texture.
 *
 * @param texture The texture.
 * @return The material.
 */
R_MaterialSpec R_MaterialDefault(R_TextureHandle texture) {
    return (R_MaterialSpec){.texture = texture};
}

/**
 * Takes a material.
 *
 * @param def The material.
 * @return The one handle, or R_MATERIAL_NONE without a material.
 */
R_MaterialHandle R_RegisterMaterial(const R_MaterialSpec *def) {
    return def ? NULL_HANDLE : R_MATERIAL_NONE;
}

/**
 * Counts the clears of the registry, which has nothing to clear.
 *
 * @return 0.
 */
uint64_t R_RegistryEpoch(void) {
    return 0;
}

/**
 * Takes a model and keeps nothing of it.
 *
 * @param model The model.
 * @return The one handle, or R_MODEL_INVALID without a model.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    return model ? NULL_HANDLE : R_MODEL_INVALID;
}

/**
 * Gives a model back.
 *
 * @param model Not read.
 */
void R_ModelRelease(R_ModelHandle model) {
    (void)model;
}

/**
 * Takes the draw of a model part.
 *
 * @param model Not read.
 * @param part Not read.
 * @param bones Not read.
 * @param bone_count Not read.
 * @param state Not read.
 * @return MOTECH_OK.
 */
int R_ModelDraw(R_ModelHandle model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                const R_ModelState *state) {
    (void)model;
    (void)part;
    (void)bones;
    (void)bone_count;
    (void)state;
    return MOTECH_OK;
}

/**
 * Takes the draw of a ribbon.
 *
 * @param vertices Not read.
 * @param count Not read.
 * @param material Not read.
 * @param state Not read.
 * @return MOTECH_OK.
 */
int R_RibbonDraw(const R_Vertex *vertices, uint32_t count, R_MaterialHandle material,
                 const R_ModelState *state) {
    (void)vertices;
    (void)count;
    (void)material;
    (void)state;
    return MOTECH_OK;
}

/**
 * Takes the draw of a piece of sky.
 *
 * @param fan Not read.
 * @param count Not read.
 * @param texture Not read.
 * @param state Not read.
 * @return MOTECH_OK.
 */
int R_SkyDraw(const R_Vertex *fan, uint32_t count, R_TextureHandle texture,
              const R_ModelState *state) {
    (void)fan;
    (void)count;
    (void)texture;
    (void)state;
    return MOTECH_OK;
}

/**
 * Takes the matrices of a view.
 *
 * @param player Not read.
 * @param projection Not read.
 * @param modelview Not read.
 * @return MOTECH_OK.
 */
int R_ViewSet(int player, const float projection[16], const float modelview[16]) {
    (void)player;
    (void)projection;
    (void)modelview;
    return MOTECH_OK;
}

/**
 * Takes the step of a view since the last tick.
 *
 * @param player Not read.
 * @param step Not read.
 * @param turn Not read.
 * @return MOTECH_OK.
 */
int R_ViewStepSet(int player, const float step[3], const float turn[2]) {
    (void)player;
    (void)step;
    (void)turn;
    return MOTECH_OK;
}

/**
 * Tells that no view is kept.
 *
 * @param player Not read.
 * @param projection Not written.
 * @param modelview Not written.
 * @return MOTECH_ERR_NOT_FOUND.
 */
int R_ViewGet(int player, float projection[16], float modelview[16]) {
    (void)player;
    (void)projection;
    (void)modelview;
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Forgets the pictures of the models, of which there are none.
 */
void R_ModelImagesForget(void) {
}

/**
 * Tells that no animated image fades, since none is drawn.
 *
 * @return False.
 */
bool R_ModelTextureInterp(void) {
    return false;
}

/**
 * Takes whether the next draws are the weapon in the hand.
 *
 * @param weapon Not read.
 */
void R_ModelWeaponSet(bool weapon) {
    (void)weapon;
}

/**
 * Takes whether the next draws are held by a fighter.
 *
 * @param held Not read.
 */
void R_ModelHeldSet(bool held) {
    (void)held;
}

/**
 * Takes whose shots leave the next draws dark.
 *
 * @param shooter Not read.
 */
void R_ModelShooter(uint64_t shooter) {
    (void)shooter;
}

/**
 * Takes whether the next draws stand on a lift.
 *
 * @param on Not read.
 */
void R_ModelElevated(bool on) {
    (void)on;
}

/**
 * Reads the light on the weapon in the hand, which is none.
 *
 * @param out Receives zeros.
 */
void R_ModelWeaponLight(R_WeaponLight *out) {
    if (out)
        *out = (R_WeaponLight){0};
}

/**
 * Takes the walls of a level piece.
 *
 * @param handle Not read.
 * @param world Not read.
 * @param bake Not read.
 * @return MOTECH_OK.
 */
int R_ModelWallsAdd(R_ModelHandle handle, const float world[16], uint32_t bake) {
    (void)handle;
    (void)world;
    (void)bake;
    return MOTECH_OK;
}

static bool s_world_built;

/**
 * Takes a part of a still prop of the level and keeps nothing of it.
 *
 * @param model Not read.
 * @param part Not read.
 * @param world Not read.
 * @param look Not read.
 * @param prop Receives 0.
 * @return MOTECH_OK.
 */
int R_WorldAdd(R_ModelHandle model, uint32_t part, const float world[16], const R_ModelState *look, uint32_t *prop) {
    (void)model;
    (void)part;
    (void)world;
    (void)look;
    *prop = 0;
    return MOTECH_OK;
}

/**
 * Notes that the level was built, which has no mesh here.
 *
 * @return MOTECH_OK.
 */
int R_WorldBuild(void) {
    s_world_built = true;
    return MOTECH_OK;
}

/**
 * Tells whether R_WorldBuild ran since the last R_WorldForget.
 *
 * @return True for a built world.
 */
bool R_WorldBuilt(void) {
    return s_world_built;
}

/**
 * Takes the light of a prop.
 *
 * @param prop Not read.
 * @param light Not read.
 * @return MOTECH_OK.
 */
int R_WorldShade(uint32_t prop, const R_ModelState *light) {
    (void)prop;
    (void)light;
    return MOTECH_OK;
}

/**
 * Takes how the next draws show a prop.
 *
 * @param prop Not read.
 * @param look Not read.
 * @return MOTECH_OK.
 */
int R_WorldShow(uint32_t prop, const R_ModelState *look) {
    (void)prop;
    (void)look;
    return MOTECH_OK;
}

/**
 * Takes that a hidden prop shows again.
 *
 * @param prop Not read.
 * @return MOTECH_OK.
 */
int R_WorldReveal(uint32_t prop) {
    (void)prop;
    return MOTECH_OK;
}

/**
 * Takes the draw of the world.
 *
 * @param frame Not read.
 * @return MOTECH_OK.
 */
int R_WorldDraw(const R_ModelState *frame) {
    (void)frame;
    return MOTECH_OK;
}

/**
 * Forgets that the level was built.
 */
void R_WorldForget(void) {
    s_world_built = false;
}

/**
 * Opens a pass of the HUD.
 *
 * @param player Not read.
 * @param view Not read.
 * @return MOTECH_OK.
 */
int R_HudBegin(int player, const R_Viewport *view) {
    (void)player;
    (void)view;
    return MOTECH_OK;
}

/**
 * Closes a pass of the HUD.
 *
 * @return MOTECH_OK.
 */
int R_HudEnd(void) {
    return MOTECH_OK;
}

/**
 * Takes a depth clear of the HUD.
 *
 * @return MOTECH_OK.
 */
int R_HudDepthClear(void) {
    return MOTECH_OK;
}

/**
 * Takes a filled rectangle of the HUD.
 *
 * @param x0 Not read.
 * @param y0 Not read.
 * @param x1 Not read.
 * @param y1 Not read.
 * @param rgba Not read.
 * @return MOTECH_OK.
 */
int R_HudFill(float x0, float y0, float x1, float y1, const uint8_t rgba[4]) {
    (void)x0;
    (void)y0;
    (void)x1;
    (void)y1;
    (void)rgba;
    return MOTECH_OK;
}

/**
 * Takes a glyph of the HUD text.
 *
 * @param language Not read.
 * @param code Not read.
 * @return MOTECH_OK.
 */
int R_HudGlyphRegister(int language, unsigned code) {
    (void)language;
    (void)code;
    return MOTECH_OK;
}

/**
 * Takes a picture of the HUD.
 *
 * @param texture Not read.
 * @param quad Not read.
 * @param rgba Not read.
 * @param blend Not read.
 * @return MOTECH_OK.
 */
int R_HudImage(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4],
               R_BlendMode blend) {
    (void)texture;
    (void)quad;
    (void)rgba;
    (void)blend;
    return MOTECH_OK;
}

/**
 * Takes a whole screen picture of the HUD.
 *
 * @param texture Not read.
 * @param quad Not read.
 * @param rgba Not read.
 * @return MOTECH_OK.
 */
int R_HudPicture(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4]) {
    (void)texture;
    (void)quad;
    (void)rgba;
    return MOTECH_OK;
}

/**
 * Takes a picture of an animation of the HUD.
 *
 * @param texture Not read.
 * @param play Not read.
 * @param quad Not read.
 * @param rgba Not read.
 * @return MOTECH_OK.
 */
int R_HudPicturePlay(R_TextureHandle texture, const R_ImagePlay *play, const R_Quad *quad,
                     const uint8_t rgba[4]) {
    (void)texture;
    (void)play;
    (void)quad;
    (void)rgba;
    return MOTECH_OK;
}

/**
 * Takes a line of text of the HUD.
 *
 * @param utf8 Not read.
 * @param x Not read.
 * @param y Not read.
 * @param scale_x Not read.
 * @param scale_y Not read.
 * @param rgba Not read.
 * @return MOTECH_OK.
 */
int R_HudTextXY(const char *utf8, float x, float y, float scale_x, float scale_y,
                const uint8_t rgba[4]) {
    (void)utf8;
    (void)x;
    (void)y;
    (void)scale_x;
    (void)scale_y;
    (void)rgba;
    return MOTECH_OK;
}

/**
 * Takes a glyph of the game font.
 *
 * @param language Not read.
 * @param code Not read.
 * @param texels Not read.
 * @param width Not read.
 * @param height Not read.
 */
void R_FontRemember(int language, unsigned code, const uint8_t *texels, int width, int height) {
    (void)language;
    (void)code;
    (void)texels;
    (void)width;
    (void)height;
}

/**
 * Takes a glyph of the game font with its cell.
 *
 * @param language Not read.
 * @param code Not read.
 * @param texels Not read.
 * @param width Not read.
 * @param height Not read.
 * @param cell_width Not read.
 */
void R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width, int height,
                        int cell_width) {
    (void)language;
    (void)code;
    (void)texels;
    (void)width;
    (void)height;
    (void)cell_width;
}

/**
 * Tells that every glyph is known, so the game decodes none for a font that nobody reads.
 *
 * @param language Not read.
 * @param code Not read.
 * @param out Receives an empty glyph, may be null.
 * @return 1.
 */
int R_FontLookup(int language, unsigned code, R_FontGlyph *out) {
    (void)language;
    (void)code;
    if (out)
        *out = (R_FontGlyph){0};
    return 1;
}

/**
 * Tells that the glyphs were never cleared.
 *
 * @return 0.
 */
unsigned R_FontGeneration(void) {
    return 0;
}

/**
 * Takes the language of the next text.
 *
 * @param language Not read.
 */
void R_FontLanguageSet(int language) {
    (void)language;
}

/**
 * Gives the language of the text, which nothing draws.
 *
 * @return 0.
 */
int R_FontLanguage(void) {
    return 0;
}

/**
 * Lays out no glyph.
 *
 * @param language Not read.
 * @param utf8 Not read.
 * @param x Not read.
 * @param y Not read.
 * @param scale_x Not read.
 * @param scale_y Not read.
 * @param out Not read.
 * @param capacity Not read.
 * @param count Receives 0.
 * @return MOTECH_OK.
 */
int R_FontLayoutXY(int language, const char *utf8, float x, float y, float scale_x, float scale_y, MoTechGlyphPlace *out,
                   size_t capacity, size_t *count) {
    (void)language;
    (void)utf8;
    (void)x;
    (void)y;
    (void)scale_x;
    (void)scale_y;
    (void)out;
    (void)capacity;
    if (count)
        *count = 0;
    return MOTECH_OK;
}

/**
 * Tells that the menus miss no glyph.
 *
 * @param language Not read.
 * @param out Receives an empty text.
 * @param cap Size of out.
 * @return 0.
 */
size_t R_FontMissingGlyphs(int language, char *out, size_t cap) {
    (void)language;
    if (out && cap)
        out[0] = '\0';
    return 0;
}

/**
 * Drops the places of the last ticks.
 */
void R_InterpGlobalReset(void) {
}

/**
 * Starts the places of a tick.
 */
void R_InterpGlobalBeginTick(void) {
}

/**
 * Takes a jump of an owner.
 *
 * @param owner Not read.
 */
void R_InterpGlobalCutOwner(uint64_t owner) {
    (void)owner;
}

/**
 * Takes a place of a tick.
 *
 * @param owner Not read.
 * @param kind Not read.
 * @param sub Not read.
 * @param tag Not read.
 * @param addr Not read.
 * @param curr Not read.
 * @param flags Not read.
 */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the game's own signature. */
void R_InterpGlobalRecord(uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag, uintptr_t addr,
                          const float curr[16], uint32_t flags) {
    (void)owner;
    (void)kind;
    (void)sub;
    (void)tag;
    (void)addr;
    (void)curr;
    (void)flags;
}

/**
 * Takes a packed place of a tick.
 *
 * @param owner Not read.
 * @param kind Not read.
 * @param sub Not read.
 * @param tag Not read.
 * @param addr Not read.
 * @param packed_fixed_64b Not read.
 * @param flags Not read.
 */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the game's own signature. */
void R_InterpGlobalRecordPackedFixed(uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag,
                                     uintptr_t addr, const void *packed_fixed_64b, uint32_t flags) {
    (void)owner;
    (void)kind;
    (void)sub;
    (void)tag;
    (void)addr;
    (void)packed_fixed_64b;
    (void)flags;
}

/**
 * Takes a bone of a thing the eye holds.
 *
 * @param owner Not read.
 * @param sub Not read.
 * @param tag Not read.
 * @param eye Not read.
 * @param curr Not read.
 */
void R_InterpGlobalRecordHeld(uint64_t owner, uint32_t sub, uint64_t tag, const float eye[16],
                              const float curr[16]) {
    (void)owner;
    (void)sub;
    (void)tag;
    (void)eye;
    (void)curr;
}

/**
 * Tells that no owner jumped, since no place is kept.
 *
 * @param owner Not read.
 * @return False.
 */
bool R_InterpGlobalOwnerCut(uint64_t owner) {
    (void)owner;
    return false;
}

/**
 * Finds the place an owner left, of which none is kept.
 *
 * @param owner Not read.
 * @param kind Not read.
 * @param sub Not read.
 * @param out Left as it is.
 * @return False.
 */
bool R_InterpGlobalLookupOwner(uint64_t owner, uint32_t kind, uint32_t sub, R_InterpSample *out) {
    (void)owner;
    (void)kind;
    (void)sub;
    (void)out;
    return false;
}

/**
 * Takes the point of an owner.
 *
 * @param owner Not read.
 * @param tag Not read.
 * @param place Not read.
 */
void R_InterpGlobalRecordPlace(uint64_t owner, uint64_t tag, const float place[3]) {
    (void)owner;
    (void)tag;
    (void)place;
}

/**
 * Gives the step of an owner since the last tick, of which none is kept.
 *
 * @param owner Not read.
 * @param step Receives zeros.
 * @return False.
 */
bool R_InterpGlobalStep(uint64_t owner, float step[3]) {
    (void)owner;
    memset(step, 0, 3 * sizeof *step);
    return false;
}

/**
 * Tells that the picture has the light of the original, so the game builds no other.
 *
 * @return R_LIGHT_MODE_AUTHENTIC.
 */
int R_LightsMode(void) {
    return R_LIGHT_MODE_AUTHENTIC;
}

/**
 * Tells that no prop shines.
 *
 * @return 0.
 */
int R_LightsPropsShine(void) {
    return 0;
}

/**
 * Tells that nothing casts a shadow.
 *
 * @return 0.
 */
int R_LightsShadowQuality(void) {
    return 0;
}

/**
 * Starts the lights of a frame.
 */
void R_LightsBeginFrame(void) {
}

/**
 * Takes the camera the lights are picked for.
 *
 * @param position Not read.
 * @param forward Not read.
 */
void R_LightsSetCamera(const float position[3], const float forward[3]) {
    (void)position;
    (void)forward;
}

/**
 * Takes a light of the frame.
 *
 * @param x Not read.
 * @param y Not read.
 * @param z Not read.
 * @param radius Not read.
 * @param r Not read.
 * @param g Not read.
 * @param b Not read.
 * @param intensity Not read.
 * @param flags Not read.
 */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the game's own signature. */
void R_LightsAdd(float x, float y, float z, float radius, float r, float g, float b, float intensity,
                 unsigned flags) {
    (void)x;
    (void)y;
    (void)z;
    (void)radius;
    (void)r;
    (void)g;
    (void)b;
    (void)intensity;
    (void)flags;
}

/**
 * Takes a light of the world.
 *
 * @param source Not read.
 * @param x Not read.
 * @param y Not read.
 * @param z Not read.
 * @param radius Not read.
 * @param r Not read.
 * @param g Not read.
 * @param b Not read.
 * @param intensity Not read.
 * @param falloff Not read.
 * @param wrap Not read.
 * @param spec_scale Not read.
 * @param flags Not read.
 */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the game's own signature. */
void R_LightsAddWorld(uintptr_t source, float x, float y, float z, float radius, float r, float g,
                      float b, float intensity, float falloff, float wrap, float spec_scale,
                      unsigned flags) {
    (void)source;
    (void)x;
    (void)y;
    (void)z;
    (void)radius;
    (void)r;
    (void)g;
    (void)b;
    (void)intensity;
    (void)falloff;
    (void)wrap;
    (void)spec_scale;
    (void)flags;
}

/**
 * Takes the light of a shot.
 *
 * @param source Not read.
 * @param shooter Not read.
 * @param position Not read.
 * @param shot Not read.
 * @param color Not read.
 * @param share Not read.
 */
void R_LightsAddShot(uintptr_t source, uint64_t shooter, const float position[3],
                     const R_Shot *shot, const float color[3], float share) {
    (void)source;
    (void)shooter;
    (void)position;
    (void)shot;
    (void)color;
    (void)share;
}

/**
 * Takes back the light of a source.
 *
 * @param source Not read.
 */
void R_LightsDropSource(uintptr_t source) {
    (void)source;
}

/**
 * Ends the lights of a frame.
 */
void R_LightsCommitFrame(void) {
}

/**
 * Finds the light of an effect, which has none.
 *
 * @param type Not read.
 * @return Null, the answer for an effect that shines nothing.
 */
const R_ParticleLight *R_ParticleLightFor(unsigned type) {
    (void)type;
    return nullptr;
}

/**
 * Tells whether an effect must stay dark.
 *
 * @param type Not read.
 * @return 0.
 */
int R_ParticleLightDark(unsigned type) {
    (void)type;
    return 0;
}

/**
 * Finds the shape of a world light.
 *
 * @param kind The kind of the light.
 * @return A profile that shines nothing, or null for an unknown kind.
 */
const R_WorldLightProfile *R_WorldLightProfileFor(unsigned kind) {
    return kind < R_WORLD_LIGHT_KIND_COUNT ? &dark_profile : nullptr;
}

/**
 * Gives the share of its light a flare still has, which is none.
 *
 * @param elapsed Not read.
 * @param total Not read.
 * @param intensity_scale Receives 0.
 * @param radius_scale Receives 0.
 */
void R_FlareLifetimeDecay(float elapsed, float total, float *intensity_scale, float *radius_scale) {
    (void)elapsed;
    (void)total;
    *intensity_scale = 0.0f;
    *radius_scale = 0.0f;
}

/**
 * Finds the light of a shot, which has none.
 *
 * @param type Not read.
 * @return Null, the answer for an effect that gives no light.
 */
const R_Shot *R_ShotFor(unsigned type) {
    (void)type;
    return nullptr;
}

/**
 * Tells whether an effect leaves soot, which nobody sees.
 *
 * @param type Not read.
 * @return False.
 */
bool R_ShotIsBlast(unsigned type) {
    (void)type;
    return false;
}

/**
 * Gives the lamp a fighter carries.
 *
 * @return A lamp that shines nothing.
 */
const R_Shot *R_ShotCarriedLamp(void) {
    return &dark_shot;
}

/**
 * Gives the share of its light a shot still has.
 *
 * @param shot Not read.
 * @param seconds Not read.
 * @return 0.
 */
float R_ShotShare(const R_Shot *shot, float seconds) {
    (void)shot;
    (void)seconds;
    return 0.0f;
}

/**
 * Places the light of a shot on its effect.
 *
 * @param shot Not read.
 * @param at Place of the effect.
 * @param toward Not read.
 * @param out Receives the place of the effect.
 */
void R_ShotPlace(const R_Shot *shot, const float at[3], const float toward[3], float out[3]) {
    (void)shot;
    (void)toward;
    memcpy(out, at, 3 * sizeof *out);
}

/**
 * Tells that a shot adds no light on the weapon in the hand.
 *
 * @param shot Not read.
 * @param out Not written.
 * @return False.
 */
bool R_ShotInHand(const R_Shot *shot, R_Shot *out) {
    (void)shot;
    (void)out;
    return false;
}

/**
 * Tells that no sprite glows.
 *
 * @param shot Not read.
 * @param frames Not read.
 * @return 0.
 */
float R_ShotGlow(const R_Shot *shot, int frames) {
    (void)shot;
    (void)frames;
    return 0.0f;
}

/**
 * Leaves a channel as it is.
 *
 * @param channel The channel.
 * @param glow Not read.
 * @return The channel.
 */
unsigned char R_ShotLift(unsigned char channel, float glow) {
    (void)glow;
    return channel;
}

/**
 * Leaves an alpha as it is.
 *
 * @param alpha The alpha.
 * @param glow Not read.
 * @return The alpha.
 */
float R_ShotFade(float alpha, float glow) {
    (void)glow;
    return alpha;
}

/**
 * Tells that no effect draws a streak.
 *
 * @param type Not read.
 * @return False.
 */
bool R_ShotTracer(unsigned type) {
    (void)type;
    return false;
}

/**
 * Tells that a streak has no shape to draw.
 *
 * @param from Not read.
 * @param to Not read.
 * @param eye Not read.
 * @param half_width Not read.
 * @param matrix Not written.
 * @return False.
 */
bool R_ShotStreak(const float from[3], const float to[3], const float eye[3], float half_width,
                  float matrix[16]) {
    (void)from;
    (void)to;
    (void)eye;
    (void)half_width;
    (void)matrix;
    return false;
}

/**
 * Turns a colour into light, which is none.
 *
 * @param shown Not read.
 * @param linear Receives zeros.
 */
void R_ShotLinear(const float shown[3], float linear[3]) {
    (void)shown;
    memset(linear, 0, 3 * sizeof *linear);
}

/**
 * Tells that no level is scanned for lava light.
 *
 * @param key Not read.
 * @return 0.
 */
int R_LavaNeedsScan(unsigned key) {
    (void)key;
    return 0;
}

/**
 * Starts the scan of a level.
 *
 * @param key Not read.
 */
void R_LavaScanBegin(unsigned key) {
    (void)key;
}

/**
 * Takes a triangle of lava.
 *
 * @param a Not read.
 * @param b Not read.
 * @param c Not read.
 */
void R_LavaAddTriangle(const float a[3], const float b[3], const float c[3]) {
    (void)a;
    (void)b;
    (void)c;
}

/**
 * Ends the scan of a level.
 */
void R_LavaScanEnd(void) {
}

/**
 * Gives the clusters of lava, of which there are none.
 *
 * @param count Receives 0.
 * @return Null.
 */
const R_LavaCluster *R_LavaClusters(int *count) {
    if (count)
        *count = 0;
    return nullptr;
}

/**
 * Picks the clusters near a place, of which there are none.
 *
 * @param x Not read.
 * @param y Not read.
 * @param z Not read.
 * @param out Not written.
 * @return 0.
 */
int R_LavaSelect(float x, float y, float z, int out[R_LAVA_MAX_LIGHTS]) {
    (void)x;
    (void)y;
    (void)z;
    (void)out;
    return 0;
}

/**
 * Adds the light of the lava, which is none.
 *
 * @param x Not read.
 * @param y Not read.
 * @param z Not read.
 * @param t Not read.
 * @return 0.
 */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the game's own signature. */
int R_LavaEmit(float x, float y, float z, float t) {
    (void)x;
    (void)y;
    (void)z;
    (void)t;
    return 0;
}

/**
 * Gives the clock the lava flickers by, which stands.
 *
 * @return 0.
 */
float R_LavaClock(void) {
    return 0.0f;
}

/**
 * Takes the baked light of a level and frees it.
 *
 * @param level Not read.
 * @param profile The light profile.
 * @param bake The bake, empty afterwards.
 * @param out Receives null, since nothing here draws with a light.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a missing argument.
 */
int R_LevelLightMake(uint32_t level, const Pack_LightProfile *profile, Pack_BakedLight *bake, R_LevelLight **out) {
    (void)level;
    if (!profile || !bake || !out)
        return MOTECH_ERR_INVALID;
    Pack_BakedLightFree(bake);
    *bake = (Pack_BakedLight){0};
    *out = nullptr;
    return MOTECH_OK;
}

/**
 * Shows no light.
 *
 * @param light Null, as R_LevelLightMake gives it.
 */
void R_LevelLightShow(R_LevelLight *light) {
    (void)light;
}

/**
 * Tells that no light is kept here.
 *
 * @param level Not read.
 * @return False.
 */
bool R_LevelLightShowKept(uint32_t level) {
    (void)level;
    return false;
}

/**
 * Tells that no light is held here.
 *
 * @param level Not read.
 * @return False.
 */
bool R_LevelLightHeld(uint32_t level) {
    (void)level;
    return false;
}

/**
 * Frees nothing, since no light is made here.
 *
 * @param light Null, as R_LevelLightMake gives it.
 */
void R_LevelLightFree(R_LevelLight *light) {
    (void)light;
}

/**
 * Takes the light of the level off.
 */
void R_LevelLightClear(void) {
}

/**
 * Finds the baked piece of a prop, which has none.
 *
 * @param sector Not read.
 * @param prop Not read.
 * @return 0.
 */
uint32_t R_LevelLightPiece(uint32_t sector, uint32_t prop) {
    (void)sector;
    (void)prop;
    return 0;
}

/**
 * Tells that no piece needs its walls.
 *
 * @param piece Not read.
 * @return False.
 */
bool R_LevelLightWallsWanted(uint32_t piece) {
    (void)piece;
    return false;
}

/**
 * Counts the pieces that still need their walls.
 *
 * @param all Receives 0, may be null.
 * @return 0.
 */
size_t R_LevelLightWallsLeft(size_t *all) {
    if (all)
        *all = 0;
    return 0;
}

/**
 * Adds the lights of the props, which is none.
 *
 * @param eye Not read.
 * @param places Not read.
 * @param count Not read.
 * @return 0.
 */
int R_PropLightsEmit(const float eye[3], const R_PropPlace *places, int count) {
    (void)eye;
    (void)places;
    (void)count;
    return 0;
}

/**
 * Takes the props that glow.
 *
 * @param eye Not read.
 * @param places Not read.
 * @param count Not read.
 */
void R_PropGlow_Keep(const float eye[3], const R_PropPlace *places, int count) {
    (void)eye;
    (void)places;
    (void)count;
}

/**
 * Gives the glows to draw, of which there are none.
 *
 * @param out Not written.
 * @param room Not read.
 * @return 0.
 */
size_t R_PropGlow_Kept(R_GlowShape *out, size_t room) {
    (void)out;
    (void)room;
    return 0;
}

/**
 * Gives the mask of a glow.
 *
 * @param kind Not read.
 * @return A mask that covers nothing.
 */
const uint8_t *R_PropGlow_Mask(R_GlowKind kind) {
    (void)kind;
    return glow_mask;
}

/**
 * Drops every mark.
 *
 * @param ground Not read.
 */
void R_Decals_Reset(R_DecalGround ground) {
    (void)ground;
}

/**
 * Tells that a hit leaves no mark.
 *
 * @param point Not read.
 * @param normal Not read.
 * @param shape Not read.
 * @param color Not read.
 * @return False.
 */
bool R_Decals_Add(const float point[3], const float normal[3], const R_DecalShape *shape,
                  const float color[4]) {
    (void)point;
    (void)normal;
    (void)shape;
    (void)color;
    return false;
}

/**
 * Ages the marks.
 */
void R_Decals_Advance(void) {
}

/**
 * Tells that a place shows no mark.
 *
 * @param place Not read.
 * @param out Not written.
 * @return False.
 */
bool R_Decals_Get(uint32_t place, R_DecalMark *out) {
    (void)place;
    (void)out;
    return false;
}

/**
 * Sets the particles level, which the server ignores.
 *
 * @param level Requested level.
 * @return True for a known level.
 */
bool R_Smoke_SetLevel(int level) {
    return level >= R_PARTICLES_ORIGINAL && level <= R_PARTICLES_ENHANCED;
}

/**
 * Gives the particles level on the server.
 *
 * @return R_PARTICLES_ORIGINAL.
 */
int R_Smoke_GetLevel(void) {
    return R_PARTICLES_ORIGINAL;
}

/**
 * Drops every plume.
 */
void R_Smoke_Reset(void) {
}

/**
 * Validates a smoke profile on the server.
 *
 * @param profile Not read.
 * @return False.
 */
bool R_Smoke_ValidateProfile(const R_SmokeProfile *profile) {
    (void)profile;
    return false;
}

/**
 * Gives the spawn smoke profile of an effect type, which leaves none on the server.
 *
 * @param type Not read.
 * @return nullptr.
 */
const R_SmokeProfile *R_Smoke_ProfileFor(unsigned type) {
    (void)type;
    return nullptr;
}

/**
 * Gives the impact smoke profile of an effect type, which leaves none on the server.
 *
 * @param type Not read.
 * @return nullptr.
 */
const R_SmokeProfile *R_Smoke_ImpactProfileFor(unsigned type) {
    (void)type;
    return nullptr;
}

/**
 * Tells that an effect leaves no smoke on the server.
 *
 * @param position Not read.
 * @param profile Not read.
 * @return False.
 */
bool R_Smoke_SpawnProfile(const float position[3], const R_SmokeProfile *profile) {
    (void)position;
    (void)profile;
    return false;
}

/**
 * Ages the smoke.
 *
 * @param seconds Not read.
 */
void R_Smoke_Advance(float seconds) {
    (void)seconds;
}

/**
 * Gives the plumes to draw, of which there are none.
 *
 * @param out Not written.
 * @param capacity Not read.
 * @return 0.
 */
size_t R_Smoke_Clouds(R_SmokeCloud *out, size_t capacity) {
    (void)out;
    (void)capacity;
    return 0;
}

/**
 * Gives the share of its alpha a puff keeps, which is none.
 *
 * @param depth Not read.
 * @return 0.
 */
float R_Smoke_NearShare(float depth) {
    (void)depth;
    return 0.0f;
}

/**
 * Gives how far a puff is drawn toward the eye, which is nothing.
 *
 * @param depth Not read.
 * @param blast_depth Not read.
 * @return 0.
 */
float R_Smoke_Pull(float depth, float blast_depth) {
    (void)depth;
    (void)blast_depth;
    return 0.0f;
}

/**
 * Gives the corners of a puff, which has no size.
 *
 * @param puff Not read.
 * @param right Not read.
 * @param up Not read.
 * @param corners Receives zeros.
 */
void R_Smoke_Corners(const R_SmokePuff *puff, const float right[3], const float up[3],
                     float corners[4][3]) {
    (void)puff;
    (void)right;
    (void)up;
    memset(corners, 0, 4 * sizeof *corners);
}

/**
 * Gives a mask of the smoke.
 *
 * @param kind Not read.
 * @return A mask that covers nothing.
 */
const uint8_t *R_Smoke_Mask(R_SmokeMask kind) {
    (void)kind;
    return smoke_mask;
}

/**
 * Gives how far a view shows. The server knows the fog setting of no player, so the far plane alone ends sight.
 *
 * @param fog_start Not read.
 * @param near_clip Not read.
 * @param far_clip Distance of the far clip plane.
 * @return far_clip.
 */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the seam takes the renderer's own signature. */
float R_FogVisibleRange(float fog_start, float near_clip, float far_clip) {
    (void)fog_start;
    (void)near_clip;
    return far_clip;
}

/**
 * Takes the light rig of an arena.
 *
 * @param rig Not read.
 */
void R_RigSet(const R_Rig *rig) {
    (void)rig;
}

/**
 * Takes the light rig off.
 */
void R_RigClear(void) {
}
