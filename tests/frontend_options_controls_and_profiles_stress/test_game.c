/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile ids, sizes and counts against the game's Controller Pak note layer, join
 * requests, team setup and arena flyover splines.
 */
#include "COMMON/CONTROLLER_STATUS.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "PORT/RUNNER_MATCH.H"
#include "in_pak.h"
#include "in_pfs.h"
#include "in_test_support.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include "ui/screens/select_state.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int g_controllerPakChannelStates[];
extern int g_controllerPakChannelStatuses[];
extern void *g_controllerPakNoteLists;

extern s32 Note_UpdateStatus(s32 ch);
extern void Note_ProbeStatus(s32 kind);
extern s32 Note_GetStatus(s32 index);
extern s32 Note_IsChannelReady(s32 index);
extern s32 Note_RefreshNotes(s32 ch);
extern s32 Note_RepairId(s32 ch);
extern s32 Note_RepairIdIfNeeded(s32 ch);
extern s32 Note_CreateAndWriteNote(s32 ch, s32 size, void *data, u8 *game_name, s32 *file_no,
                                   u8 *ext_name, u8 *company, u8 *code);
extern s32 Note_DeleteNote(s32 ch, s32 index);
extern s32 Note_ReadNoteInfo(s32 ch, s32 index, s32 *exists, u8 *name, u8 *ext, s32 *size,
                             u8 *company, u8 *code);
extern s32 Note_ReadNoteData(s32 slot, s32 noteIndex, void *destination, s32 length);
extern s32 Note_SaveNote(s32 ch, s32 size, void *data, u8 *name, u8 *ext, u8 *code);
extern s32 Note_CountFreeNotes(s32 ch, s32 *count);
extern int Note_GetFreePages(int slot, int *pages);
extern s32 Note_GetNoteGameName(s32 index, s32 entry, char **out);
extern s32 Note_GetNoteExtension(s32 index, s32 entry, char **out);
extern s32 Note_GetNotePageCount(s32 index, s32 entry, s32 *out);
extern s32 Note_FindNoteByName(void *name, s32 channel, s32 *noteIndex);

extern void Join_ResetJoinRequestEntries(void);
extern s32 Join_CountUsedSlots(void);
extern s32 Join_GetJoinRankThreshold(s32 column, s32 row);
extern s32 Join_GetJoinRequestRank(void);
extern s32 Join_CycleJoinRequestRank(s32 a, s32 b, u32 c, s32 d);
extern s32 Frontend_SelectNextJoinModel(void *a, void *b, void *c, s32 d);
extern s32 Frontend_SelectPreviousJoinModel(void *a, void *b, void *c, s32 d);
extern s32 Random_AddStageOpponent(u8 *request);
extern void Random_SetupRandomTeams(void);

extern void Track_BuildWeightedSpline(s32 count, CVector3 *points, f32 *weights, Spline *spline);
extern CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
extern CVector3 Track_GetTrackEyePosition(f32 t);
extern CVector3 Track_GetTrackTargetPosition(f32 t);
extern f32 Track_EvaluateTrackScalar(f32 t);

static const s32 k_hostile[] = {INT_MIN, INT_MIN + 1, -1000000, -1, INT_MAX - 1, INT_MAX};
enum { HOSTILE = sizeof k_hostile / sizeof k_hostile[0] };

/* The controller lock of the cartridge: one thread drives the cards here. */
s32 Control_AcquireControllerLock(s32 wait) {
    (void)wait;
    return 0;
}
void Control_ReleasePakLock(void) {}
void Control_ReadControllerStates(void) {}

/* The game heap: exact host blocks, so an overrun shows under the address sanitizer. Like the real
 * heap, which drops with its level, it takes back at the end whatever a caller kept. */
static void *s_heap[64];

void *Cache_AllocateMemory(s32 size) {
    for (size_t i = 0; i < sizeof s_heap / sizeof s_heap[0]; i++) {
        if (s_heap[i] == NULL) {
            s_heap[i] = malloc((size_t)size);
            return s_heap[i];
        }
    }
    return NULL;
}
void Cache_FreeMemory(void *memory) {
    for (size_t i = 0; i < sizeof s_heap / sizeof s_heap[0]; i++) {
        if (s_heap[i] == memory) {
            s_heap[i] = NULL;
        }
    }
    free(memory);
}
static void drop_heap(void) {
    for (size_t i = 0; i < sizeof s_heap / sizeof s_heap[0]; i++) {
        free(s_heap[i]);
        s_heap[i] = NULL;
    }
}

static void *s_resource_data;
static struct CacheResourceBlockView s_block;
static int s_resources_held;

struct CacheResourceBlockView *Cache_AllocateResource(s32 unused, s32 bytes, u32 flags,
                                                      void *context) {
    (void)unused, (void)flags, (void)context;
    Test_Check(bytes > 0 && s_resources_held == 0, "one scratch buffer of a real size at a time");
    s_resource_data = malloc((size_t)bytes);
    s_block.data = s_resource_data;
    s_resources_held = 1;
    return &s_block;
}
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    Test_Check(resource == &s_block && s_resources_held == 1, "the scratch buffer goes back once");
    free(s_resource_data);
    s_resources_held = 0;
}
void Cache_DrainAndCompactResources(s32 mode) {
    (void)mode;
}
s32 Cache_GetResourceActivityState(void) {
    return 1;
}
void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}

/* The pack of one flyover: a clip table, which starts with its clip count, of one clip with an eye
 * path, a target path and its freeze flags, and a scalar track. */
static int s_pack_root, s_clip;
static s32 s_clip_count = 1;
static s32 s_flags[2];
static _Alignas(16) u8 s_eye[8 + 64 * 36];
static _Alignas(16) u8 s_scalar[64];

void *GetPackSection(void *table, s32 index) {
    if (table == &s_pack_root) {
        return index == 0 ? (void *)&s_clip_count : (void *)s_scalar;
    }
    if (table == &s_clip_count) {
        return &s_clip;
    }
    return index == 2 ? (void *)s_flags : (void *)s_eye;
}

static void card_is(const char *path) {
    Test_Check(motech_cvar_set(motech_engine_cvars(InTest_Engine()), "in_pak1", path) == MOTECH_OK,
               "card cvar");
}

/** A channel out of range or with no card, and a note out of range, are refused by every note call.
 */
static void check_note_refusals(void) {
    s32 value = 123;
    int pages = 123;
    char *text = NULL;
    u8 bytes[32] = {0};
    u8 name[17] = {0};

    for (int i = 0; i <= HOSTILE; i++) {
        const s32 ch = i < HOSTILE ? k_hostile[i] : 4;
        Test_Check(Note_GetStatus(ch) == -2 && !Note_IsChannelReady(ch), "no such channel");
        Note_ProbeStatus(ch);
        Test_Check(Note_UpdateStatus(ch) == 0 && Note_RefreshNotes(ch) == -2,
                   "no such channel to refresh");
        Test_Check(Note_DeleteNote(ch, 0) == -2 && Note_ReadNoteData(ch, 0, bytes, 32) == -2,
                   "no channel data");
        Test_Check(Note_ReadNoteInfo(ch, 0, &value, name, bytes, &value, bytes, bytes) == -2,
                   "no channel info");
        Test_Check(Note_CountFreeNotes(ch, &value) == -2 && Note_GetFreePages(ch, &pages) == -2,
                   "no channel room");
        Test_Check(Note_GetNoteGameName(ch, 0, &text) == -2 &&
                       Note_GetNoteExtension(ch, 0, &text) == -2 &&
                       Note_GetNotePageCount(ch, 0, &value) == -2,
                   "no channel notes");
        Test_Check(Note_CreateAndWriteNote(ch, 256, bytes, name, &value, bytes, bytes, bytes) ==
                           -2 &&
                       Note_SaveNote(ch, 256, bytes, name, bytes, bytes) == -2,
                   "no channel to write");
        Test_Check(Note_RepairId(ch) == -2 && Note_RepairIdIfNeeded(ch) == -2,
                   "no channel to repair");
        Test_Check(Note_FindNoteByName(name, ch, &value) == 0, "no channel to search");
    }
    Test_Check(value == 123 && pages == 123 && text == NULL, "a refused call writes nothing");
}

/** A note with an overlong lower case name and foreign letters saves, reads back and decodes inside
 * its fields. */
static void check_note_round_trip(void) {
    static PakDirectory directories[4];
    static u8 data[512], back[512];
    static u8 name[40] = "rage wars \xff\x01 overlong name";
    static u8 ext[8] = "z~\x80";
    static u8 company[2] = {0xFF, 0xFF};
    static u8 code[4] = {0xFF, 0x80, 0x00, 0x01};
    u8 read_name[17], read_ext[4], read_company[3], read_code[5];
    s32 file = -1, exists = -1, size = -1, count = -1, found = -1;
    int pages = -1;

    g_controllerPakNoteLists = directories;
    card_is("notes.mpk");
    Note_ProbeStatus(0);
    Test_Check(Note_GetStatus(0) == 0 && !Note_IsChannelReady(0), "a new card is ready");

    const s32 sizes[] = {INT_MIN, -1, 0, 123 * 256 + 1, INT_MAX};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        Test_Check(Note_CreateAndWriteNote(0, sizes[i], data, name, &file, ext, company, code) ==
                           -1 &&
                       Note_SaveNote(0, sizes[i], data, name, ext, code) == -1 &&
                       Note_ReadNoteData(0, 0, back, sizes[i]) == -1,
                   "a note of no real size");
    }
    for (int i = 0; i < HOSTILE; i++) {
        Test_Check(Note_DeleteNote(0, k_hostile[i]) == -1 &&
                       Note_ReadNoteData(0, k_hostile[i], back, 32) == -1 &&
                       Note_ReadNoteInfo(0, k_hostile[i], &exists, read_name, read_ext, &size,
                                         read_company, read_code) == -2 &&
                       Note_GetNotePageCount(0, k_hostile[i], &size) == -2,
                   "a note out of range");
    }

    for (size_t i = 0; i < sizeof data; i++) {
        data[i] = (u8)(i * 37u);
    }
    Test_Check(Note_CreateAndWriteNote(0, sizeof data, data, name, &file, ext, company, code) ==
                       0 &&
                   file == 0,
               "the note saves");
    Test_Check(Note_ReadNoteData(0, file, back, 300) == 0 && memcmp(back, data, 300) == 0 &&
                   back[300] == 0,
               "a read copies only the length asked for");
    Test_Check(Note_ReadNoteData(0, 15, back, 32) == -1, "an empty note has no data");

    memset(read_name, 0x5A, sizeof read_name);
    memset(read_ext, 0x5A, sizeof read_ext);
    Test_Check(Note_ReadNoteInfo(0, file, &exists, read_name, read_ext, &size, read_company,
                                 read_code) == 0 &&
                   exists == 1 && size == 2,
               "the note reports two pages");
    Test_Check(memchr(read_name, 0, sizeof read_name) && memchr(read_ext, 0, sizeof read_ext),
               "texts end");
    Test_Check(memcmp(read_company, company, 2) == 0 || read_company[2] == 0, "the company ends");
    Test_Check(Note_FindNoteByName(read_name, 0, &found) == 1 && found == file,
               "found by its decoded name");
    Test_Check(Note_FindNoteByName("", 0, NULL) == 1, "an empty note has the empty name");
    Test_Check(Note_CountFreeNotes(0, &count) == 0 && count == 15, "fifteen notes are free");
    Test_Check(Note_GetFreePages(0, &pages) == 0 && pages == 121, "two of the 123 pages are taken");
    Test_Check(Note_DeleteNote(0, file) == 0 && Note_CountFreeNotes(0, &count) == 0 && count == 16,
               "the note goes");

    /* Every id block lost: the card asks for repair and the repair says it cannot. */
    memset(IN_PakImage(0), 0, 256);
    Note_UpdateStatus(0);
    Test_Check(Note_GetStatus(0) == -4 && Note_RepairIdIfNeeded(0) == -1 && Note_RepairId(0) == -1,
               "a card with no id is named damaged");
    card_is("");
    Note_UpdateStatus(0);
    Test_Check(Note_GetStatus(0) == -2, "a card that left is no card");
}

/** Saved join requests with any id, tier or rank score, rank and step inside their tables. */
static void check_join_requests(void) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int i = 0; i < HOSTILE; i++) {
        const s32 value = k_hostile[i];
        Test_Check(Join_GetJoinRankThreshold(value, 0) == 0 &&
                       Join_GetJoinRankThreshold(1, value) == 0,
                   "no such rank column or row");
        /* Id -1 is an empty table entry, so a search for it finds one. */
        Test_Check(Join_FindJoinModelIndex(value, 0) == 0 &&
                       (value == -1 || Join_FindJoinModelIndex(0, value) == 0),
                   "no such model");

        UI_SelectStateGet()->bot = value;
        Test_Check(Join_CycleJoinRequestRank(0, 0, 0, 0) == MOTECH_ERR_INVALID &&
                       Frontend_SelectNextJoinModel(NULL, NULL, NULL, 0) == MOTECH_ERR_INVALID &&
                       Frontend_SelectPreviousJoinModel(NULL, NULL, NULL, 0) == MOTECH_ERR_INVALID,
                   "no such request");

        UI_SelectStateGet()->bot = 1;
        Join_ResetJoinRequestEntries();
        g_joinRequestEntries[1].variant = value;
        g_joinRequestEntries[1].word8 = value;
        Test_Check(Frontend_SelectNextJoinModel(NULL, NULL, NULL, 0) == MOTECH_ERR_INVALID &&
                       Frontend_SelectPreviousJoinModel(NULL, NULL, NULL, 0) == MOTECH_ERR_INVALID,
                   "no such tier");
        Test_Check(Join_CycleJoinRequestRank(0, 0, 0, 0) == 0 &&
                       g_joinRequestEntries[1].word8 >= 0 && g_joinRequestEntries[1].word8 < 5,
                   "a hostile rank steps back into range");

        for (int e = 0; e < 3; e++) {
            g_joinRequestEntries[e].id = e == 0 ? value : INT_MAX;
            g_joinRequestEntries[e].variant = value;
        }
        const s32 rank = Join_GetJoinRequestRank();
        Test_Check(rank >= 0 && rank <= 4, "a rank is one of five");
    }

    Join_ResetJoinRequestEntries();
    Test_Check(Join_CountUsedSlots() == 0 && Join_GetJoinRequestRank() == 0, "no request");
    UI_SelectStateGet()->bot = 2;
    g_joinRequestEntries[2].variant = 0;
    for (int step = 0; step < 2 * 3 * 17; step++) {
        const int status = step < 3 * 17 ? Frontend_SelectNextJoinModel(NULL, NULL, NULL, step)
                                         : Frontend_SelectPreviousJoinModel(NULL, NULL, NULL, step);
        Test_Check(status == 0 && g_joinRequestEntries[2].id != -1 &&
                       g_joinRequestEntries[2].variant >= 0 &&
                       g_joinRequestEntries[2].variant < 3 &&
                       memchr(g_joinRequestEntries[2].name, 0, sizeof g_joinRequestEntries[2].name),
                   "every step lands on a real model");
    }
}

/** A full table takes no opponent, hostile team and rank bytes are bounded, and the demo seats two
 * to four. */
static void check_team_setup(void) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    static const u8 teams[] = {0, 1, 2, 3, 4, 127, 255};
    for (size_t t = 0; t < sizeof teams; t++) {
        u8 request[3] = {20, teams[t], 255};
        memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
        for (int join = 0; join < COM_SEAT_MAX; join++) {
            const int seat = join < 8 ? 7 - join : join;
            Test_Check(Random_AddStageOpponent(request) == seat,
                       "the seats of the cartridge fill from the highest, then the ones past them");
            const Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[seat];
            Test_Check((u8)player->team < 3 && player->character >= 0 && player->character < 11 &&
                           memchr(player->name, 0, sizeof player->name),
                       "a random opponent is a real one");
        }
        Shared_PlayerSettingsRecord before[COM_SEAT_MAX];
        memcpy(before, g_gameSettings.playerSettings, sizeof before);
        Test_Check(Random_AddStageOpponent(request) == -1 &&
                       memcmp((const u8 *)before, (const u8 *)g_gameSettings.playerSettings, sizeof before) == 0,
                   "a full table takes no one");
    }

    for (int seed = 0; seed < 500; seed++) {
        Com_RngReseed((u32)seed);
        memset(&g_gameSettings, 0xA5, sizeof g_gameSettings);
        Random_SetupRandomTeams();
        int seated = 0;
        for (int i = 0; i < 8; i++) {
            const Shared_PlayerSettingsRecord *player = &g_gameSettings.playerSettings[i];
            Test_Check(player->enabled == 0 || (player->enabled == 1 && i >= 4),
                       "only the demo seats fill");
            if (player->enabled == 1) {
                seated++;
                Test_Check(memchr(player->name, 0, sizeof player->name) != NULL, "a seat is named");
            }
        }
        Test_Check(seated >= 2 && seated <= 4, "two to four players");
    }

    Test_Check(Runner_PinnedWeapon(NULL) == -1 && Runner_PinnedWeapon(&g_gameSettings) == -1,
               "no such seat");
    Random_NoteRunnerWeapon(NULL, INT_MAX, "");
    RunnerMatch match = {0};
    for (int i = 0; i < HOSTILE; i++) {
        match.start = k_hostile[i];
        match.humans = k_hostile[i];
        Test_Check(Runner_SeatWeapon(&match, k_hostile[i]) == -1 &&
                       Runner_SeatWeapon(NULL, 0) == -1,
                   "no weapon for no seat");
    }
}

static bool finite3(CVector3 v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

/** Paths of one to many keys, repeated points and repeated times build and sample without leaving
 * their records. */
static void check_splines(void) {
    static const int counts[] = {1, 2, 3, 4, 37, 64};
    static CVector3 points[64];
    static f32 weights[64];
    static const f32 times[] = {-INFINITY, -1e30f, -1.0f, 0.0f, 0.5f, 1.0f, 1e30f, INFINITY, NAN};
    Spline *spline = (Spline *)s_eye;
    static struct Shared_MenuContext cinema;
    static struct {
        int pack;
    } unused;
    (void)unused;

    cinema.resource = &s_pack_root;
    g_cinemaSequenceState = &cinema;
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        const int count = counts[c];
        for (int shape = 0; shape < 3; shape++) {
            /* Shape 0 moves, shape 1 stands still, shape 2 moves with two keys on each time. */
            for (int i = 0; i < count; i++) {
                points[i] = (CVector3){shape == 1 ? 3.0f : (f32)i,
                                       shape == 1 ? 4.0f : (f32)(i * i % 7), 5.0f};
                const int pair = i / 2;
                weights[i] = (f32)(shape == 2 ? pair : i);
            }
            memset(s_eye, 0, sizeof s_eye);
            Track_BuildWeightedSpline(count, points, weights, spline);
            Test_Check(spline->count == count && spline->nodeSize == 36,
                       "the record says what it holds");
            for (size_t t = 0; t < sizeof times / sizeof times[0]; t++) {
                for (s_flags[0] = 0; s_flags[0] < 2; s_flags[0]++) {
                    s_flags[1] = s_flags[0];
                    Test_Check(finite3(Track_GetTrackEyePosition(times[t])) &&
                                   finite3(Track_GetTrackTargetPosition(times[t])),
                               "every time samples a place");
                }
            }
            s_flags[0] = s_flags[1] = 0;
            const CVector3 last = Track_GetTrackEyePosition(INFINITY);
            const CVector3 first = Track_GetTrackEyePosition(NAN);
            Test_Check(last.x == points[count - 1].x && first.x == points[0].x,
                       "the ends hold the end keys");
        }
    }
    for (int i = 0; i < HOSTILE; i++) {
        if (k_hostile[i] < 0) {
            const CVector3 none = Track_EvaluateCameraSpline(NULL, k_hostile[i], 1.0f);
            Test_Check(none.x == 0.0f && none.y == 0.0f && none.z == 0.0f,
                       "a path of no keys is the origin");
        }
    }

    s32 *track = (s32 *)s_scalar;
    f32 *keys = (f32 *)(track + 2);
    keys[0] = 10.0f, keys[1] = 1.0f, keys[2] = 20.0f, keys[3] = 2.0f;
    track[1] = 2;
    Test_Check(Track_EvaluateTrackScalar(NAN) == 10.0f &&
                   Track_EvaluateTrackScalar(-INFINITY) == 10.0f &&
                   Track_EvaluateTrackScalar(INFINITY) == 20.0f &&
                   Track_EvaluateTrackScalar(1e30f) == 20.0f,
               "a scalar holds its end keys");
    static const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; r++) {
        for (int tick = 0; tick <= 3 * rates[r]; tick++) {
            const f32 value = Track_EvaluateTrackScalar((f32)tick / (f32)rates[r]);
            Test_Check(value >= 9.999f && value <= 20.001f,
                       "a blend stays between its keys at every tick rate");
        }
    }
    for (int i = 0; i < HOSTILE; i++) {
        if (k_hostile[i] < 0) {
            track[1] = k_hostile[i];
            Test_Check(isfinite(Track_EvaluateTrackScalar(1.5f)),
                       "an empty scalar track has a value");
        }
    }
}

int main(void) {
    Test_Check(IN_PakInit(motech_engine_cvars(InTest_Engine()),
                          motech_engine_fs(InTest_Engine())) == MOTECH_OK,
               "the card store starts");
    Com_RngReseed(984);
    check_note_refusals();
    check_note_round_trip();
    check_join_requests();
    check_team_setup();
    check_splines();
    drop_heap();
    IN_PakShutdown();
    InTest_Destroy();
    puts("fcps game passed");
    return 0;
}
