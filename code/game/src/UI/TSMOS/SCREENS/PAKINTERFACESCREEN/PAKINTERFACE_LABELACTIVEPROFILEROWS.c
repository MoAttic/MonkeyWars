#include "PORT/STORAGE_VIEW.H"
#include "COMMON/NAME.H"
#include "FRONTEND/PAKMENU.H"
#include "TYPES.H"
#include "FRONTEND/PAKINTERFACE_LABELACTIVEPROFILEROWS.H"

/* Labels player p's roster rows: for each of the four 400 byte records of g_localPlayerProfiles whose byte 0xE is
   clear and whose owner byte 0xD is p, when the matching status record of g_gameSettings is active and not a bot, the
   text of the next row item points at the record. The row items of the window of p's record in the block
   g_pakProfileScreenState points to are ids 698, 741, 742 and 743. */

enum { PROFILE_RECORDS = 4 };
#define PROFILE_RECORD_BYTES 400L

static const s32 g_rosterRowIds[PROFILE_RECORDS] = {698, 741, 742, 743};

extern u8 g_localPlayerProfiles[];
#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotIndices ProfilePlayerBytes()

#include "COMMON/PROFILE_FIELDS.H"
#define g_profileSlotEnabledFlags ((s8 *)(ProfileStorage() + 0xe))

extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, struct MatchSetupGlobals)
extern struct Label *Node_FindWidgetByResourceId(void *, s32);

void PAKInterface_LabelActiveProfileRows(s32 player) {
    struct PakMenuController *menu = ((struct PakMenuController *)(g_pakProfileScreenState));
    const struct MatchSetupGlobals *globals = &g_gameSettings;
    s32 row = 0;
    s32 record;
    for (record = 0; record < PROFILE_RECORDS; record++) {
        if (g_profileSlotEnabledFlags[record * PROFILE_RECORD_BYTES] == 0 &&
            g_profileSlotIndices[record * PROFILE_RECORD_BYTES] == player && globals->status[record].active == 1 &&
            globals->status[record].m_IsBot == 0) {
            struct Label *widget =
                Node_FindWidgetByResourceId(((void *)(menu->players[player].menuWidget)), g_rosterRowIds[row]);
            ((widget->text) = (&g_localPlayerProfiles[record * PROFILE_RECORD_BYTES]));
            row++;
        }
    }
}
