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
#include "COMMON/RUNTIME_GLOBALS.H"
extern void Cache_MarkResourceInUse(s32 heap, void **resource);
#include "PORT/GAME_FAIL.H"

/** Part filter of Geometry_DrawOwnerFilteredPass: the owner's flag 0x400 lets the fade parts through. */
static bool owner_filter(uint32_t mode, uint32_t part, void *context) {
    (void)part;
    return (mode & (uint32_t)GEOMETRY_PART_MODE_MASK) != (uint32_t)GEOMETRY_PART_MODE_MASK ||
           ((uint32_t)((SharedPlayer *)context)->fxFlags & 0x400U) != 0U;
}

/* Draws every part of a model resource with the one untextured material g_geometryOverrideMaterial and the fill set to the
 * fade, skipping parts whose mode bits are all set unless the owner's flag 0x400 is set. */
void Geometry_DrawOwnerFilteredPass(void **resource, void *owner, void *matrix, s32 segment, Shared_ParticleLighting *lights, void *textures, s32 variation) {
    const MeshMaterial *shared = &g_geometryOverrideMaterial;
    GeometrySurface surface = {.flags = (uint32_t)shared->flags};
    GeometryTint tint;
    GeometryLook look;
    g_menuModelFillEnabled = GEOMETRY_FILL_FADE;
    memcpy(surface.prim, shared->primaryColor, sizeof surface.prim);
    memcpy(surface.env, shared->secondaryColor, sizeof surface.env);
    Geometry_TintCurrent(&tint);
    const GeometryLookResult result = Geometry_PartLook(&surface, &tint, &look);
    if (result == GEOMETRY_LOOK_REFUSED)
        G_Fatal("Geometry_DrawOwnerFilteredPass: fill %d is refused", tint.fill);
    if (result == GEOMETRY_LOOK_SKIP)
        return;
    Cache_MarkResourceInUse(0, resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, variation, &look, owner_filter, owner);
}

/** Context of the character part filter: the owner's profile and the three flags its state computed. */
typedef struct CharacterFilter {
    const Shared_PlayerSettingsRecord *state;
    s32 hide;
    s32 bonus;
    s32 glow;
} CharacterFilter;

/**
 * Part filter of the character draws. On the special character 18 the part must equal the bits of the variant, 40, 32 or
 * 24, or be a fade or bonus part whose flag is set. On any other character the 0x38, 0x30 and 0x10 groups are drawn only
 * when the matching flag is set.
 * @param flags Flag word of the part.
 * @param part Part index.
 * @param context A CharacterFilter.
 * @return True to draw the part.
 */
static bool character_filter(uint32_t mode, uint32_t part, void *context) {
    const CharacterFilter *c = context;
    const uint32_t bits = mode & (uint32_t)GEOMETRY_PART_MODE_MASK;
    (void)part;
    const bool shield = bits == 0x38 && c->hide != 0;
    const bool flag = bits == 0x30 && c->bonus != 0;
    const bool tagged = g_matchRoundCounters.m_bFragTagOn != 0 && c->state->fragTagEnabled != 0;
    if (c->state->character == 18 && !tagged) {
        uint32_t wanted = 40u;
        if (c->state->variant != 0)
            wanted = c->state->variant == 1 ? 32u : 24u;
        return bits == wanted || shield || flag;
    }
    if (bits == 0x38)
        return shield;
    if (bits == 0x30)
        return flag;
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
    out->state = owner->record;
    out->hide = 0;
    out->bonus = 0;
    out->glow = 0;
    if (settings->enabled != 0 && out->state->character == 11 && out->state->controlMode != 0)
        out->hide = 0 < settings->m_nBastilleShield;
    if ((uint32_t)owner->fxFlags & 0x8000U)
        out->hide = 1;
    if (0.0f < owner->glowDuration)
        out->glow = 1;
    if (g_matchRoundCounters.m_bCTFOn != 0 && out->state->fragTagEnabled == 1)
        out->bonus = 1;
}

/**
 * Draws the body of a dead character with the parts its record asks for and none of a fade, a bonus or a glow.
 */
void Geometry_DrawFallenParts(void **resource, const struct Shared_PlayerSettingsRecord *record, void *matrix, void *lights,
                              int32_t variation) {
    CharacterFilter filter = {.state = record};
    Geometry_DrawResourceParts(resource, matrix, 1, lights, variation, 0, character_filter, &filter);
}

bool Geometry_FallenPartShows(const struct Shared_PlayerSettingsRecord *record, uint32_t mode) {
    CharacterFilter filter = {.state = record};
    return character_filter(mode, 0, &filter);
}

/**
 * Draws a character model, choosing each part by its mode bits and the owner's fade, bonus and glow state.
 */
void Geometry_DrawCharacterParts(void **resource, struct SharedPlayer *owner, void *matrix, s32 segment, void *lights, int32_t variation) {
    CharacterFilter filter;
    character_flags(owner, &filter);
    Cache_MarkResourceInUse(0, resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, variation, 0, character_filter, &filter);
}
