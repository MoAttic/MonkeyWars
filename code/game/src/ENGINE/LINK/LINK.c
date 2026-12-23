#include "include_asm.h"
#include "GAMECORE/EXTERNS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "GAMECORE/CODE.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "TYPES.H"
#include "COMMON/MATH_HELPERS.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDPLAYER.H"
#include "GAMECORE/LINK_SUMWORLDSECTIONCOUNTS.H"
#include "RENDER/GETPACKSECTION.H"

extern s32 g_gameFrameCounter;



f32 Link_GetLightAnimationOffset(void *link)
{
  SceneLightVolume *volume = link;
  u32 animationSeedValue;
  s32 idx;
  animationSeedValue = volume->animationSeed;
  idx = g_gameFrameCounter + ((((animationSeedValue % 7) & 0xFF) + 1) * 16);
  idx = idx % 90;
  return (f32) g_lightAnimationOffsetTable[idx];
}


/* Sums the size field of the record GetPackSection returns for each entry of the g_world_AchieveUpdateresultsscreen table and returns the total.
   Adapted from alEvtqNew with the loop over the global entry table and the accumulated return changed. */






/* Adds packed per-axis byte offsets to each entry of a vertex list. */







s32 Link_SumWorldSectionCounts(void) {
    s32 total = 0;
    s32 i;

    for (i = 0; i < g_world.sectorCount; i++) {
        total += ((struct ActorAnimationEventTable *)GetPackSection(((void *)(*((void **)(g_world.sectors[i].resource)))), 2))->entryCount;
#line 133
    }
    return total;
}

void Link_ApplyPackedVertexDeltas(void *table, s32 count, CVector3 *vtx) {
    Table *t;
    s32 zero;
    s32 i;
    s32 *d;
    s32 w;
    s32 dx;
    s32 dy;
    s32 dz;

    t = GetPackSection(table, 1);
#line 149
    if (t->count != 0) {
        zero = 0;
        i = zero;
        d = t->deltas;
        if (count > zero) {
            do {
                w = d[i];
                dx = (s32)((u32)(w & 0xFF0000) << 8) >> 23;
                dy = ((s32)((u32)w << 16) >> 24) * 2;
                dz = (s32)((u32)w << 24) >> 23;
                vtx[i].x += (f32)dx;
                vtx[i].y += (f32)dy;
                vtx[i].z += (f32)dz;
                i++;
            } while (i < count);
        }
    }
}
