#include "COMMON/ENTRYRECAT6C.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/NAME.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* Marks a player's record as ready for the next round: clears its pending counters, and on mode 1 advances its tier, gives the newly reached tier its default entry and flags the acquired handle for the notice sent to 0xE74. */

extern void *SmpOverlay_GetSlotValue(void *, s32);







s32 PAKInterface_MoveNameCursorForward(s32 unusedA, s32 unusedB, s32 index, s32 mode)
{
  s32 slot = index & 0xFFFF;
  s32 offset = slot * 2920;
  void *handle;
#if __SIZEOF_POINTER__ > 4
  if ((GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].state) == 12)
#else
#line 24
  if ((g_pakProfileScreenState->players[slot].state) == 12)
#endif
  {
#if __SIZEOF_POINTER__ > 4
    handle = SmpOverlay_GetSlotValue(GUEST_GET(GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->list, void *), slot);
#else
#line 26
    handle = SmpOverlay_GetSlotValue(GUEST_PTR(g_pakProfileScreenState->list, void *), slot);
#endif
#line 27
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].nameTimer = 0;
#else
#line 27
    g_pakProfileScreenState->players[slot].nameTimer = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].namePhase = 2;
#else
#line 28
    g_pakProfileScreenState->players[slot].namePhase = 2;
#endif
    if (mode == 1)
    {
#if __SIZEOF_POINTER__ > 4
      s32 tier = (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].nameCursor) + 1;
#else
#line 31
      s32 tier = (g_pakProfileScreenState->players[slot].nameCursor) + 1;
#endif
      if (tier < 7)
      {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].nameCursor = tier;
#else
#line 34
        g_pakProfileScreenState->players[slot].nameCursor = tier;
#endif
      }
      {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].name[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].nameCursor].available == 0) {
#else
#line 37
        if (g_pakProfileScreenState->players[slot].name[g_pakProfileScreenState->players[slot].nameCursor].available == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
          GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].name[GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[slot].nameCursor].available = 65;
#else
#line 38
          g_pakProfileScreenState->players[slot].name[g_pakProfileScreenState->players[slot].nameCursor].available = 65;
#endif
        }
      }
      ((struct WidgetFlagsView *)(handle))->alpha = 0xFF;
      SoundElement_PlayFlatSound(3700);
    }
  }
 do { return 0; } while (0);
}
