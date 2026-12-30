#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OSPIHANDLE_S.H"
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
#include "ENGINE/LINK/LINK.H"

extern s32 g_gameLoopFrameCount;


f32 Link_GetLightAnimationOffset(void *link)
{
  SceneLightVolume *volume = link;
  u32 animationSeedValue;
  s32 idx;
  animationSeedValue = volume->animationSeed;
  /* Unsigned: the authored frame count wraps, and a negative index would read before the table. */
  idx = (s32)(((u32)g_gameLoopFrameCount + (((animationSeedValue % 7U) + 1U) * 16U)) % 90U);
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
    u32 w;
    s32 dx;
    s32 dy;
    s32 dz;

    t = GetPackSection(table, 1);
#line 149
    if (t->count != 0) {
        zero = 0;
        i = zero;
        d = t->deltas;
        /* The table holds one word for each vertex it moves. A longer vertex list keeps its tail. */
        if (count > t->count) {
            count = t->count;
        }
        if (count > zero) {
            do {
                w = (u32)d[i];
                /* Three signed bytes, each a step of two units. */
                dx = (s32)(s8)(w >> 16U) * 2;
                dy = (s32)(s8)(w >> 8U) * 2;
                dz = (s32)(s8)w * 2;
                vtx[i].x += (f32)dx;
                vtx[i].y += (f32)dy;
                vtx[i].z += (f32)dz;
                i++;
            } while (i < count);
        }
    }
}
