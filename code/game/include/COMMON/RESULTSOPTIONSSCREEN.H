#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RESULTSOPTIONSSCREEN_H
#define COMMON_RESULTSOPTIONSSCREEN_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

struct ResourceSmpFlickerCreateFlickerWidget;

/** The trials of the game, one row of g_trialCatalogueStages each. */
enum { TRIAL_CATALOGUE_COUNT = 36, TRIAL_CATALOGUE_BYTES = 5 };

/** What the trial map shows: the seat whose profile it reads, the trial under the cursor and one bit per trial. */
typedef struct TrialCatalogue {
    s32 player;
    s32 selection;
    u8 owned[TRIAL_CATALOGUE_BYTES];   /* the trials a player may choose */
    u8 pending[TRIAL_CATALOGUE_BYTES]; /* those of them that are open and not finished */
} TrialCatalogue;

struct PlayerSettingsOptionRow;
struct PlayerSettingsOptionRow {
    s32 portrait; /* character portrait image id shown in result and selection rows */
    f32 scale[4];
    f32 distance[4];
    CVector3 position[4];
    s32 light[4];
    s32 tailWords[3]; /* table data, unread: keeps the 0x70 byte stride of g_characterPortraitRecords */
};

struct ResourceSmpFlickerCreateFlickerWidget;

struct Pair;
struct Pair {
    s32 a;
    s32 b;
    struct {
        s32 id;
    } c;
};

struct ResourceSmpFlickerCreateFlickerWidget;

struct ResultsOptionEntry;
struct ResultsOptionEntry {
    s32 id;
    s32 first;
    s32 second;
    s32 neighbors[4];
};

struct TableFrontendMarkLinkedTrialsAvailable;
struct TableFrontendMarkLinkedTrialsAvailable {
    u8 pad0;
    u8 first;
    u8 items[3];
};

#if defined(__has_include)
#endif
#endif
