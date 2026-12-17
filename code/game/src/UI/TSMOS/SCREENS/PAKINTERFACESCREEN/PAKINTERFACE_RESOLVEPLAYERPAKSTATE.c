#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "COMMON/NAME.H"
#include "FRONTEND/PAKMENU.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/MENURECAT24.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_FINDEMPTYPROFILESLOT.H"
#include "FRONTEND/PAKINTERFACE_AREPROFILESLOTSEMPTY.H"
#include "FRONTEND/FRONTEND_CHECKOWNEDPROFILEIDS.H"

/* Updates a player menu state from controller status, available saves, and the current menu phase. */


extern s32 Note_GetStatus(s32);
extern s32 Note_FindNoteByName(void *, s32, s32 *);
extern s32 PAKInterface_ReadRecordsNote(s32, s32);
extern void PAKInterface_RefreshPlayerPanel(s32);
void PAKInterface_ResolvePlayerPakState(s32 player)
{
  s32 random;
  s32 done = 1;
  s32 result;
  s32 status = Note_GetStatus(player);
  short one = done;
  do
  {
    switch (status)
    {
      case -4:

      case -3:

      case -1:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 3;
#else
#line 34
        g_pakProfileScreenState->players[player].state = 3;
#endif
        break;

      case 0:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase == 6)
#else
#line 38
        if (g_pakProfileScreenState->phase == 6)
#endif
      {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].next;
#else
#line 40
        g_pakProfileScreenState->players[player].state = g_pakProfileScreenState->players[player].next;
#endif
      }
      else
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        if (Note_FindNoteByName(((g_pakProfileGameNames)[g_languageIndex]), player, &result) == one)
#else
#if __SIZEOF_POINTER__ > 4
        if (Note_FindNoteByName((GUEST_GET(g_pakProfileGameNameFixed, char *)), player, &result) == one)
#else
#line 46
        if (Note_FindNoteByName((g_pakProfileGameNameFixed), player, &result) == one)
#endif
#endif
      {
        if (PAKInterface_ReadRecordsNote(player, result) == one)
        {
#if __SIZEOF_POINTER__ > 4
          GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].next;
#else
#line 51
          g_pakProfileScreenState->players[player].state = g_pakProfileScreenState->players[player].next;
#endif
#if __SIZEOF_POINTER__ > 4
          switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase)
#else
#line 52
          switch (g_pakProfileScreenState->phase)
#endif
          {
            case 0:
              if (PAKInterface_FindEmptyProfileSlot(player) == (-1))
            {
#if __SIZEOF_POINTER__ > 4
              GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 24;
#else
#line 57
              g_pakProfileScreenState->players[player].state = 24;
#endif
            }
              break;

            case 7:
              if (PAKInterface_AreProfileSlotsEmpty(player) == one)
            {
#if __SIZEOF_POINTER__ > 4
              GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 15;
#else
#line 64
              g_pakProfileScreenState->players[player].state = 15;
#endif
            }
              break;

            case 2:
              if (PAKInterface_AreProfileSlotsEmpty(player) == one)
            {
#if __SIZEOF_POINTER__ > 4
              GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 25;
#else
#line 71
              g_pakProfileScreenState->players[player].state = 25;
#endif
            }
            else
#if __SIZEOF_POINTER__ > 4
              if ((GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].host == one) && (PAKInterface_FindEmptyProfileSlot(player) == (-1)))
#else
#line 74
              if ((g_pakProfileScreenState->players[player].host == one) && (PAKInterface_FindEmptyProfileSlot(player) == (-1)))
#endif
            {
#if __SIZEOF_POINTER__ > 4
              GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 24;
#else
#line 76
              g_pakProfileScreenState->players[player].state = 24;
#endif
            }
              break;

            case 5:
              if (Frontend_CheckOwnedProfileIds(player) == 0)
            {
#if __SIZEOF_POINTER__ > 4
              GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 21;
#else
#line 83
              g_pakProfileScreenState->players[player].state = 21;
#endif
            }
              break;

          }

        }
      }
      else
      {
#if __SIZEOF_POINTER__ > 4
        switch (GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->phase)
#else
#line 93
        switch (g_pakProfileScreenState->phase)
#endif
        {
          case 0:

          case 1:

          case 7:
            random = Graphu64_NextRandom();
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 15;
#else
#line 101
            g_pakProfileScreenState->players[player].state = 15;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].profile = (random % 9999999) + 1;
#else
#line 102
            g_pakProfileScreenState->players[player].profile = (random % 9999999) + 1;
#endif
            break;

          case 5:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 21;
#else
#line 106
            g_pakProfileScreenState->players[player].state = 21;
#endif
            break;

          case 4:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].next;
#else
#line 110
            g_pakProfileScreenState->players[player].state = g_pakProfileScreenState->players[player].next;
#endif
            break;

          case 2:

          case 3:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = 25;
#else
#line 116
            g_pakProfileScreenState->players[player].state = 25;
#endif
            break;

        }

      }
        break;

      case -5:

      case -2:

      default:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_pakProfileScreenState, struct PakMenuController *)->players[player].state = one;
#else
#line 129
        g_pakProfileScreenState->players[player].state = one;
#endif
        break;

    }

  }
  while (done == 0);
  PAKInterface_RefreshPlayerPanel(player);
}
