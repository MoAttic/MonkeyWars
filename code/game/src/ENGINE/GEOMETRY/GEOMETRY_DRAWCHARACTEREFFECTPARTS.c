#include "PORT/STORAGE_VIEW.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MODEL_RENDER.H"
#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "abi.h"
#include "TYPES.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RENDERCOUNTERS.H"
extern int Graphu64_NextRandom(void);
extern unsigned char g_tintedModelSharedMaterial[];
#define g_tintedModelSharedMaterial STORAGE_VIEW(g_tintedModelSharedMaterial, char)
extern void Cache_MarkResourceInUse(s32 heap, void **resource);
extern f32 g_geometryDefaultTintColor, g_geometryDefaultTintAlpha;
extern CGameStatus g_matchRoundCounters;
extern const f32 g_geometryOpaqueTintAlpha;

/** Draws every part of a model resource in the colours of the shared tint material. */
void Geometry_DrawSharedMaterialModel(void **resource, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    const MeshMaterial *shared = (const MeshMaterial *)&g_tintedModelSharedMaterial;
    Cache_MarkResourceInUse(0, resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, shared->primaryColor, shared->secondaryColor, 0, 0);
}

/** Part filter of Geometry_DrawOwnerFilteredPass: the owner's flag 0x400 lets the fade parts through. */
static bool owner_filter(uint32_t flags, uint32_t part, void *context) {
    (void)part;
    return (flags & GEOMETRY_PART_MODE_MASK) != GEOMETRY_PART_MODE_MASK || (((PlayerDamageFlagsView *)context)->flags & 0x400);
}

/* Draws every part of a model resource in the colours of g_geometryOverrideMaterial with the fill set to the first
 * mode, skipping parts whose mode bits are all set unless the owner's flag 0x400 is set. The call advances the random
 * stream as the original did. */
void Geometry_DrawOwnerFilteredPass(void **resource, void *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 pass) {
    const MeshMaterial *shared = (const MeshMaterial *)&g_geometryOverrideMaterial;
    Graphu64_NextRandom();
    g_menuModelFillEnabled = 1;
    Cache_MarkResourceInUse(0, resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, shared->primaryColor, shared->secondaryColor, owner_filter, owner);
}

/** Context of the character part filter: the owner's profile and the three flags its state computed. */
typedef struct CharacterFilter {
    AiProfile *state;
    s32 hide;
    s32 bonus;
    s32 glow;
    bool effect;
} CharacterFilter;

/**
 * Part filter of the character draws. On the special character 18 the part must equal the bits of the variant, in the
 * effect pass 0x28, 0x20 and 0x18, in the body pass 40, 32 and 24 or a fade or bonus part whose flag is set. On any
 * other character the 0x38, 0x30 and 0x10 groups are drawn only when the matching flag is set.
 * @param flags Flag word of the part.
 * @param part Part index.
 * @param context A CharacterFilter.
 * @return True to draw the part.
 */
static bool character_filter(uint32_t flags, uint32_t part, void *context) {
    const CharacterFilter *c = context;
    const uint32_t bits = flags & GEOMETRY_PART_MODE_MASK;
    (void)part;
    if (c->state->character == 18 && (g_matchRoundCounters.m_bFragTagOn == 0 || c->state->bonus == 0)) {
        if (c->effect) {
            static const uint32_t wanted[3] = {0x28, 0x20, 0x18};
            return c->state->variant >= 0 && c->state->variant <= 2 && bits == wanted[c->state->variant];
        }
        const uint32_t wanted = c->state->variant == 0 ? 40u : c->state->variant == 1 ? 32u : 24u;
        return bits == wanted || (bits == 0x38 && c->hide != 0) || (bits == 0x30 && c->bonus != 0);
    }
    if (bits == 0x38 && c->hide == 0)
        return false;
    if (bits == 0x30 && c->bonus == 0)
        return false;
    if (bits == 0x10 && c->glow == 0)
        return false;
    return true;
}

/**
 * Fills the hide, bonus and glow flags of a character from the match rules and its owner.
 * @param owner Player that owns the model.
 * @param out Filter context to fill.
 */
static void character_flags(struct SharedPlayer *owner, CharacterFilter *out) {
    CGameStatus *settings = &g_matchRoundCounters;
    out->state = (AiProfile *)owner->record;
    out->hide = 0;
    out->bonus = 0;
    out->glow = 0;
    if (settings->enabled != 0 && out->state->character == 11 && out->state->enabled != 0)
        out->hide = 0 < settings->m_nBastilleShield;
    if (owner->fxFlags & 0x8000)
        out->hide = 1;
    if (0.0f < owner->glowDuration)
        out->glow = 1;
    if (g_matchRoundCounters.m_bCTFOn != 0 && out->state->bonus == 1)
        out->bonus = 1;
}

/**
 * Draws a character model, choosing each part by its mode bits and the owner's fade, bonus and glow state.
 */
void Geometry_DrawCharacterParts(void **resource, struct SharedPlayer *owner, void *matrix, s32 segment, void *lights, const uint8_t *prim, const uint8_t *env, bool effect) {
    CharacterFilter filter = {.effect = effect};
    character_flags(owner, &filter);
    Cache_MarkResourceInUse(0, resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, prim, env, character_filter, &filter);
}

/**
 * Draws the character parts of the effect pass in the shared tint colours with the default tint fill, choosing each
 * part by its mode bits.
 */
void Geometry_DrawCharacterEffectParts(void **resource, struct SharedPlayer *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 pass) {
    const MeshMaterial *shared = (const MeshMaterial *)&g_tintedModelSharedMaterial;
    if (matrix == 0) {
        return;
    }
    g_menuModelFillColor[0] = g_menuModelFillColor[1] = g_menuModelFillColor[2] = g_geometryDefaultTintColor;
    g_menuModelFillColor[3] = g_geometryDefaultTintAlpha;
    g_menuModelFillEnabled = 3;
    Geometry_DrawCharacterParts(resource, owner, matrix, segment, lights, shared->primaryColor, shared->secondaryColor, true);
    g_menuModelFillEnabled = 0;
}

/**
 * Draws every part of a model resource in the gold tint colours of the shared material with the opaque tint alpha.
 */
void Geometry_DrawModelWithSharedMaterial(void **resource, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    MeshMaterial *shared;
    if (matrix == 0) {
        return;
    }
    Graphu64_NextRandom();
    shared = (MeshMaterial *)&g_tintedModelSharedMaterial;
    shared->secondaryColor[0] = 128;
    shared->secondaryColor[1] = 95;
    shared->secondaryColor[2] = 34;
    shared->secondaryColor[3] = 240;
    shared->primaryColor[0] = 219;
    shared->primaryColor[1] = 184;
    shared->primaryColor[2] = 119;
    shared->primaryColor[3] = 64;
    g_menuModelFillColor[3] = g_geometryOpaqueTintAlpha;
    g_menuModelFillEnabled = 1;
    Cache_MarkResourceInUse(0, resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, shared->primaryColor, shared->secondaryColor, 0, 0);
}
