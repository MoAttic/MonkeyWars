/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native 3D model, sky, ribbon, and camera view submission API replacing R_Capture.
 */
#ifndef R_MODEL_H
#define R_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "assets/pack_model.h"
#include "assets/pack_texture.h"
#include "motech/light_reach.h"
#include "motech/scene.h"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque handle to a registered renderable model. */
typedef uint32_t R_ModelHandle;

/** Invalid handle sentinels. The material and texture sentinels are the registry's own R_MATERIAL_NONE and R_TEXTURE_NONE. */
#define R_MODEL_INVALID 0u
#define R_MATERIAL_INVALID R_MATERIAL_NONE
#define R_TEXTURE_INVALID R_TEXTURE_NONE

/**
 * Where R_ModelRegister reads the image of a material from. The composition root binds one over the mounted pack.
 */
typedef struct R_ModelImageSource {
    /** Loads the pack image at path into out. Returns MOTECH_OK or a negative MoTechStatus. */
    int (*load)(void *user, const char *path, Pack_Image *out);
    /** Releases the pixels load allocated. */
    void (*release)(void *user, Pack_Image *image);
    /** Passed to every call. */
    void *user;
    /** Loads the normal map that belongs to the pack image at path. Returns MOTECH_ERR_NOT_FOUND for an image with none. A
     * source whose images have no maps leaves it null. */
    int (*normal)(void *user, const char *path, Pack_Image *out);
} R_ModelImageSource;

/** The texture variation of a draw that steps through the images of a material by the game clock and names none. */
enum { R_VARIATION_CYCLE = -1 };

/**
 * Sets whether a draw that steps through the images of a material fades each one into the next (r_texAnimInterp). It takes
 * the draws after it, so it changes while the game runs. A material that names a mode of its own keeps it. Starts off, where
 * one whole image shows at a time as in the original.
 * @param on True to fade.
 */
void R_ModelTextureInterpSet(bool on);

/**
 * Tells what R_ModelTextureInterpSet set last, so a caller need not find the images of a play that would not show.
 * @return True when animated images fade.
 */
bool R_ModelTextureInterp(void);

/**
 * How a draw mixes its texel, its shade (the vertex colour after lighting) and its two colours. In the formulas T is the
 * texel, S the shade, P prim and E env. A duotone runs from E where the texel is black to P where it is white.
 */
typedef enum R_ColorMix {
    R_MIX_MODULATE = 0,  /* T * S * P in colour and in alpha */
    R_MIX_FLAT,          /* P, with alpha P. The texel is not read */
    R_MIX_FLAT_LIT,      /* P * S, with alpha P. The texel is not read */
    R_MIX_TEXEL,         /* T, with alpha T * P */
    R_MIX_TEXEL_LIT,     /* T * S, with alpha T * P */
    R_MIX_DUOTONE,       /* (P - E) * T + E, with alpha T * P */
    R_MIX_DUOTONE_LIT,   /* ((P - E) * T + E) * S, with alpha T * P */
    R_MIX_DUOTONE_FADED, /* (P - E) * T + E, with alpha T * S */
    R_MIX_COUNT
} R_ColorMix;

/** What a draw does to the mixed colour with env. Only R_MIX_FLAT_LIT, R_MIX_TEXEL and R_MIX_TEXEL_LIT take a fill. */
typedef enum R_ColorFill {
    R_FILL_NONE = 0,
    R_FILL_FADE,      /* the alpha times the env alpha */
    R_FILL_TINT,      /* the colour moved toward env by the env alpha */
    R_FILL_TINT_FADE, /* the colour moved toward env by the env alpha, and the alpha times the prim alpha */
    R_FILL_COUNT
} R_ColorFill;

/**
 * Per-draw render state for native models, ribbons, and sky domes.
 */
typedef struct R_ModelState {
    R_Viewport view;
    R_Scissor scissor;
    R_ColorMix mix;
    R_ColorFill fill;
    uint8_t prim[4];
    uint8_t env[4];
    R_LightState lights;
    /* The light the caller computed for each vertex the game lights itself, 255 is full scale, one entry for each lit slot
     * of the model (Pack_Model lit_slots). It replaces lights on those vertices. Null when the draw has none. */
    const uint8_t (*vertex_light)[3];
    uint32_t vertex_light_count; /* must equal the model's lit_count when vertex_light is given */
    /* Which image of each material a model draw shows: a variation from 0 up, modulo the images of the material, or
     * R_VARIATION_CYCLE. A ribbon and a sky name their texture and read neither this nor the clock. */
    int32_t variation;
    uint32_t clock; /* game frames since the start, which R_VARIATION_CYCLE steps by. R_FrameClockSet adds the part of a
                     * picture between two of them */
    /* An animation the caller steps by a clock of its own. A model draw that names its variation, or a ribbon, fades through
     * it where a cycle would fade, and shows the variation or the texture it names whole everywhere else. */
    R_ImagePlay play;
    R_FogState fog;
    R_BlendMode blend;
    /* How far before the solid surfaces of the scene the draw starts to fade, in world units (r_soft.h), or 0 for none. Only a
     * draw that tests depth and blends by alpha or adds its light may set it. */
    float soft;
    bool zbuffer;
    bool preview; /* a menu portrait or model: it takes its own lights and none of the level behind it */
    bool slides;  /* stands in the left steel door of a menu page and moves with it (R_FrameSlideSet) */
    bool overlay; /* draws over the 2D of the frame, among parts that share a depth of their own */
    bool level;   /* a placed level prop, whose corners are welded to the level lattice (r_weld.h) */
    /* Nothing shows through the draw: a part that would blend by its alpha hides what is behind it, and only its texels
     * with no alpha stay open. A part that adds its light keeps doing so. */
    bool solid;
    uint64_t owner;
    /* The body the draw belongs to, which casts one shadow with all its draws and in every view, or 0 to cast none. A preview
     * shades itself alone, under every level lighting. */
    uint64_t caster;
    /* The baked piece of a placed level prop, its index in the bake on screen counted from 1, or 0 for none. */
    uint32_t bake;
    /* An item to pick up. The light of a level lights its solid parts, never under a floor that keeps them readable, and they
     * cast a shadow. Its clear parts keep the shade of the original and those with no shade glow by themselves. With no light of the level it is drawn as if
     * this were false and casts nothing. */
    bool pickup;
    /* How far the thing drawn moved since the frame before, in world units, so a picture between two frames shows it on the
     * way beside an eye that is on its own. Zero for a thing that stands still and for a draw with an owner, whose poses hold
     * its motion. */
    float step[3];
} R_ModelState;

/**
 * Registers a loaded Pack_Model for native 3D rendering.
 * @param model Loaded pack model geometry and materials.
 * @return Non-zero R_ModelHandle or R_MODEL_INVALID on error.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model);

/**
 * Counts the models registered since the program started, released ones too.
 * @return The count.
 */
uint64_t R_ModelsMade(void);

/**
 * Releases a registered render model handle.
 * @param model Handle previously returned by R_ModelRegister.
 */
void R_ModelRelease(R_ModelHandle model);

/**
 * Draws one skinned or articulated part of a registered model.
 * @param model Registered model handle.
 * @param part Part index within the model.
 * @param bones Array of column-major 4x4 bone transform matrices.
 * @param bone_count Number of matrices in bones.
 * @param state Draw state, lighting, fog, and interpolation owner key.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_ModelDraw(R_ModelHandle model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                const R_ModelState *state);

/**
 * Draws all parts of a static registered model under one world transform.
 * @param model Registered model handle.
 * @param world Column-major 4x4 world transform matrix.
 * @param state Draw state, lighting, fog, and interpolation owner key.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_ModelDrawStatic(R_ModelHandle model, const float world[16], const R_ModelState *state);

/**
 * Draws a dynamic particle or effect ribbon strip.
 * @param vertices Vertex array forming the ribbon strip.
 * @param count Number of vertices.
 * @param material Registered material handle.
 * @param state Draw state, lighting, and fog parameters.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_RibbonDraw(const R_Vertex *vertices, uint32_t count, R_MaterialHandle material, const R_ModelState *state);

/**
 * Draws a native sky fan with a registered sky texture.
 * @param fan Vertex array forming the sky geometry.
 * @param count Number of vertices.
 * @param texture Registered sky texture handle.
 * @param state Draw state and fog parameters.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_SkyDraw(const R_Vertex *fan, uint32_t count, R_TextureHandle texture, const R_ModelState *state);

/**
 * Sets the active projection and modelview matrices for one player view.
 * @param player Zero-based player viewport index.
 * @param projection Column-major 4x4 projection matrix.
 * @param modelview Column-major 4x4 modelview matrix.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int R_ViewSet(int player, const float projection[16], const float modelview[16]);

/**
 * Says how far the eye of a view moved and turned since the frame before, so the pictures until the next frame show the world
 * on the way there and not in one jump. R_ViewSet starts a view with no step. The weapon in the hand follows neither, and the
 * sky follows the turn alone.
 * @param player Zero-based player viewport index of a view that is set.
 * @param step World units the eye moved.
 * @param turn Radians the eye turned to the right and up, without the turn that R_FrameLatch puts on every picture.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a step or a turn that is not finite, or MOTECH_ERR_NOT_FOUND for a view never set.
 */
int R_ViewStepSet(int player, const float step[3], const float turn[2]);

/**
 * Reads back the matrices R_ViewSet stored for a player.
 * @param player Zero-based player viewport index.
 * @param projection Receives the column-major projection, or nullptr.
 * @param modelview Receives the column-major modelview, or nullptr.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the player never set a view.
 */
int R_ViewGet(int player, float projection[16], float modelview[16]);

/**
 * Binds the source of material images. Without one, a model with a textured material is refused.
 * @param source Source to bind, or nullptr to unbind. The struct is copied.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a source lacks load or release.
 */
int R_ModelBindImages(const R_ModelImageSource *source);

/**
 * A registration loads each image path once. This forgets the paths, so the next registration loads them again: for a
 * source whose files changed under the same binding, as a remounted pack.
 */
void R_ModelImagesForget(void);

/**
 * Marks the following draws as the first person weapon, lit by every light and not only the world lights.
 * @param weapon True to start the weapon pass, false to end it.
 */
void R_ModelWeaponSet(bool weapon);

/**
 * Marks the following draws as things held to the camera, as an effect at the muzzle of the weapon in the hand. The late
 * turn of a picture (R_FrameLatch) leaves them where they are on screen. The draws of the weapon itself are always held.
 * @param held True to start, false to end.
 */
void R_ModelHeldSet(bool held);

/**
 * Names whose body the following draws show, with what it holds. It takes only R_SHOT_SELF_SHARE of the lights that
 * R_LightsAddShot was given for the same shooter.
 * @param shooter Any number that stays with the shooter, or 0 to end.
 */
void R_ModelShooter(uint64_t shooter);

/**
 * Marks the following draws as level geometry that hangs or moves, such as a lift or a floating platform. A caster among them
 * is lit as the level is and throws its shadow as far as the floor under it may lie.
 * @param on True to start, false to end.
 */
void R_ModelElevated(bool on);

/**
 * Starts a frame: releases the frame's draw storage and the models released during the last frame. Called by R_FrameBegin.
 */
void R_ModelFrameBegin(void);

/**
 * Leaves the draws of the open frame out: each is checked and nothing of it is recorded. Called by R_FrameUnseen.
 */
void R_ModelFrameUnseen(void);

/** What the weapon in the hand measured in the last finished frame, for the log of a capture. */
typedef struct R_WeaponLight {
    float eye[3];  /* world units */
    float shown;   /* how bright the brightest third of the walls in view is, before the exposure */
    uint32_t walls; /* how many of the thirty looks met a wall */
    float reach;   /* how far away the wall in the middle of the view is, world units */
    float amount;  /* the light the weapon gets */
    float lamps;   /* what the lamps would give it alone */
    float level;   /* what it takes of them */
} R_WeaponLight;

/**
 * Reads what the last weapon in the hand measured.
 * @param out Receives it, zero when no weapon was lit by a light profile.
 */
void R_ModelWeaponLight(R_WeaponLight *out);

/**
 * Ends the draws of a frame: plans the shadow tiles of the bodies that were drawn and fills the lights that the passes
 * of the frame point at. Calling it again gives the same result.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM, or the refusal of a light or of the shadow plan.
 */
int R_ModelFrameFinish(void);

/**
 * Hands the solid triangles of a placed level prop to the light of the level, so they hold lamps off bodies.
 * @param handle Registered model that the prop shows.
 * @param world Column major matrix that places it.
 * @param bake Its piece, which R_LevelLightWallsWanted asks for.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND for an unknown model, or MOTECH_ERR_NOMEM.
 */
int R_ModelWallsAdd(R_ModelHandle handle, const float world[16], uint32_t bake);

/**
 * Places every model draw of the frame whose owner published a new pose between its last two poses, with its light as it
 * falls there. The passes of the draws point at the same vertices as before. A ribbon, a level prop and a draw with
 * vertex_light keep the pose they were drawn in. Called by the renderer plugin for each picture.
 * @param phase How far the picture stands from the tick before, 0, to the newest tick, 1.
 */
void R_ModelsPose(float phase);

/* The calls from here to R_ModelShutdown are for r_world.c alone, which holds the still level on MoTech World. */

/** One part of a still level prop as the static mesh takes it, in the world. */
typedef struct R_ModelStaticMesh {
    MoTechSceneVertex *vertices;
    uint32_t *indices;
    uint32_t vertex_count;
    uint32_t index_count;
    bool mirrored; /* the placement mirrors the mesh, so its faces wind the other way */
    bool inward;   /* the normals are the turned round ones of a mirrored placement */
    bool baked;    /* one vertex for each corner, whose red and green hold its place in the baked images */
} R_ModelStaticMesh;

/** One range of the static mesh as a view draws it. */
typedef struct R_ModelStaticDraw {
    R_ModelHandle model;
    uint32_t part;
    const R_ModelState *state;
    bool mirrored, inward, baked; /* as R_ModelStaticMesh has them */
    uint32_t mesh;                /* the device's handle of the static mesh */
    uint32_t first_index;
    uint32_t index_count;
    uint32_t vertex_count; /* of the whole mesh */
    MoTechLightBox box;    /* around the range, in the world */
    MoTechLightBox faces;  /* around the flat normals of its triangles, on the side of the normals in the mesh */
} R_ModelStaticDraw;

/**
 * Checks that a part of a still prop can stand in the static mesh.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND for an unknown model.
 */
int R_ModelStaticCheck(R_ModelHandle model, uint32_t part, const float world[16], const R_ModelState *look);

/**
 * Places a part in the world, welded to the level lattice (r_weld.h).
 * @param out Receives the arrays, which R_ModelStaticFree releases. Empty on a failure.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND or MOTECH_ERR_NOMEM.
 */
int R_ModelStaticBuild(R_ModelHandle model, uint32_t part, const float world[16], const R_ModelState *look,
                       R_ModelStaticMesh *out);

/** Releases the arrays of a static mesh and zeroes it. */
void R_ModelStaticFree(R_ModelStaticMesh *mesh);

/**
 * Gives the colours of the vertices of a part that is not baked, as the frame's lights and the draw state make them.
 * @param rgba Receives four floats for each vertex.
 * @param count The vertex count of the part.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or MOTECH_ERR_NOT_FOUND.
 */
int R_ModelStaticColors(R_ModelHandle model, uint32_t part, const float world[16], const R_ModelState *state, float *rgba,
                        uint32_t count);

/**
 * Records the pass of one range of the static mesh in the active view.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND without a view or a model, MOTECH_ERR_NOMEM or the refusal of the pass.
 */
int R_ModelStaticSubmit(const R_ModelStaticDraw *draw);

/** Names the level light that decides which walls are baked: 0 for none. */
uint64_t R_ModelLevelStamp(void);

/** Names what of the frame's lights the colours of the vertices hang on. */
uint64_t R_ModelShadeStamp(void);

/** Tells whether the open frame records nothing (R_ModelFrameUnseen). */
bool R_ModelFrameSkips(void);

/**
 * Gives the matrix of the active view that the draws are placed on the screen with, with the depth range of the GPU.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when no view was set.
 */
int R_ModelViewClip(float clip[16]);

/**
 * Releases every model, the stored views and the draw storage, and clears the bound image source.
 */
void R_ModelShutdown(void);

#ifdef __cplusplus
}
#endif

#endif
