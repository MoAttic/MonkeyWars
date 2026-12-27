/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bounds and failure cases of the menu track, Controller Pak, cheat and character units. */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/CONTROLLER_STATUS.H"
#include "COMMON/ENTRYRECAT0V3.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/WORLD.H"
#include "MENU/PAK_DIRECTORY_VIEWS.H"
#include "PORT/CHEATS.H"
#include "PORT/GAME_OPTIONS.H"
#include "TYPES.H"
#include "input/in_pfs.h"

static int s_failures;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition);                     \
            s_failures++;                                                                          \
        }                                                                                          \
    } while (0)

/* Units under test. */
s32 Track_HasNoTrackRequestItems(void);
void Menu_ProcessTrackItemEvents(void);
void Track_BuildWeightedSpline(s32 count, CVector3 *points, f32 *weights, Spline *spline);
CVector3 Track_EvaluateCameraSpline(SplineNode *nodes, s32 count, f32 w);
CVector3 Track_EvaluateTrackColor(f32 t);
f32 Track_EvaluateTrackOpacity(f32 t);
f32 Track_EvaluateTrackScalar(f32 t);
void Track_DrawLetterboxBands(void);
s32 Note_SaveNote(s32 ch, s32 size, void *data, u8 *name, u8 *ext, u8 *code);
s32 Note_ReadNoteData(s32 slot, s32 note, void *destination, s32 length);
s32 Note_GetStatus(s32 index);
u32 Note_BytesToPakPages(u32 bytes);

/* ---- the world, the menu record and the pack files ---- */

static Shared_MenuContext s_context;
void *g_cinemaSequenceState = &s_context;
Shared_World g_world;
GameSession g_gameSession;

/* A pack is its section count, one offset per section and the total size, then the sections. */
void *GetPackSection(void *table, s32 index) {
    const u32 *words = table;

    if (index < 0 || (u32)index >= words[0]) {
        (void)fprintf(stderr, "FAIL: pack section %d of %u\n", (int)index, (unsigned)words[0]);
        exit(EXIT_FAILURE);
    }
    return (u8 *)table + words[1 + index];
}

static u32 *pack(u32 count, const void *const *sections, const size_t *sizes) {
    size_t total = ((size_t)count + 2u) * 4u;
    for (u32 i = 0; i < count; i++) {
        total += (sizes[i] + 3u) & ~(size_t)3u;
    }
    u32 *out = calloc(1, total);
    size_t at = ((size_t)count + 2u) * 4u;
    out[0] = count;
    for (u32 i = 0; i < count; i++) {
        out[1 + i] = (u32)at;
        memcpy((u8 *)out + at, sections[i], sizes[i]);
        at += (sizes[i] + 3u) & ~(size_t)3u;
    }
    out[1 + count] = (u32)at;
    return out;
}

/* A resource whose section `index` is the given bytes, the sections before it empty. */
static void use_section(s32 index, const void *bytes, size_t size) {
    static u32 *resource;
    static const u32 none[2];
    const void *sections[4] = {none, none, none, none};
    size_t sizes[4] = {sizeof none, sizeof none, sizeof none, sizeof none};

    sections[index] = bytes;
    sizes[index] = size;
    free(resource);
    resource = pack(4, sections, sizes);
    s_context.resource = resource;
}

/* ---- track item events ---- */

static int s_triggered;
s32 g_cinemaPlaybackFlag;
const char g_cinemaDirectoryText[] = "Cinema";

s32 Cinema_IsSequenceActive(void) {
    return 1;
}
void Link_ActivateTrigger(Record14 *item) {
    (void)item;
    s_triggered++;
}
void Scene_SetTriggerStateBit(Shared_World *world, Record14 *item, s32 mode) {
    (void)world;
    (void)item;
    (void)mode;
}

/* The by id request is off while cinema playback is off, so the pack loader is never reached. */
s32 LocatePackSection(s32 *bundle, s32 lookup, s32 index, s32 *size) {
    (void)bundle;
    (void)lookup;
    (void)index;
    *size = 0;
    return 0;
}
void *Cache_RequestResource(void) {
    return NULL;
}
void Cache_UnlockResource(void) {}
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: fatal %s\n", format);
    exit(EXIT_FAILURE);
}

static void test_item_references(void) {
    /* One record past each count: a reference to it must neither be read nor written. */
    static Record14 records[2], alternates[2];

    records[1] = (Record14){.active = 1, .mode = 5};
    alternates[1] = (Record14){.active = 1, .mode = 5};
    g_world.recordArray = records;
    g_world.alternateRecordArray = alternates;
    g_world.recordCount = 1;
    g_world.alternateRecordCount = 1;

    struct {
        s32 word, count;
        Triple refs[3];
    } list = {0, 3, {{0, 0, 1}, {0, 1, 1}, {0, 0, -1}}};
    use_section(2, &list, sizeof list);
    CHECK(Track_HasNoTrackRequestItems() == 1);

    struct {
        s32 word, count;
        TrackTimedItemEvent events[3];
    } timed = {0, 3, {{0.0f, 0, 1}, {0.0f, 1, 1}, {0.0f, 0, 0}}};
    use_section(2, &timed, sizeof timed);
    s_context.time = 1.0f;
    s_context.end = 2.0f;
    s_context.sequenceAdvanceRequested = 1;
    s_triggered = 0;
    g_gameSession.clockPaused = 1;
    Menu_ProcessTrackItemEvents();
    CHECK(s_triggered == 0 && records[0].flags == 0); /* a camera over a paused match opens nothing in it */
    g_gameSession.clockPaused = 0;
    Menu_ProcessTrackItemEvents();
    CHECK(s_triggered == 1);
    CHECK(records[1].flags == 0);
    CHECK(alternates[1].flags == 0);
    CHECK(records[0].flags == 1);
    Menu_ProcessTrackItemEvents();
    CHECK(s_triggered == 1);
}

/* ---- spline construction and sampling ---- */

static int s_blocks;

void *Cache_AllocateMemory(s32 size) {
    s_blocks++;
    return malloc(size > 0 ? (size_t)size : 1u);
}
void Cache_FreeMemory(void *memory) {
    s_blocks--;
    free(memory);
}
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z};
}

static void test_splines(void) {
    CVector3 points[4] = {{1, 2, 3}, {4, 5, 6}, {4, 5, 6}, {7, 8, 9}};
    f32 weights[4] = {0.0f, 1.0f, 1.0f, 2.0f};
    Spline *spline = calloc(1, sizeof *spline + 3 * sizeof(SplineNode));

    for (s32 count = 0; count <= 4; count++) {
        s_blocks = 0;
        Track_BuildWeightedSpline(count, points, weights, spline);
        CHECK(s_blocks == 0);
        CHECK(spline->count == count);
    }
    const f32 samples[] = {NAN,          -INFINITY, -1.0f, 0.0f,    1.0f / 984.0f,
                           1.0f / 37.0f, 1.0f,      2.0f,  INFINITY};
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) {
        const CVector3 at = Track_EvaluateCameraSpline(spline->nodes, spline->count, samples[i]);
        CHECK(isfinite(at.x) && isfinite(at.y) && isfinite(at.z));
    }
    free(spline);
}

static void test_duration(void) {
    /* One clip with no keys, then one of two keys that ends at 3 seconds. */
    struct {
        u32 word;
        s32 count;
    } empty = {0x7FC00000u, 0};
    struct {
        u32 word;
        s32 count;
        TrackTransformKey keys[2];
    } two = {0, 2, {{.time = 1.0f}, {.time = 3.0f}}};
    const void *empty_part[] = {&empty};
    const size_t empty_size[] = {sizeof empty};
    const void *two_part[] = {&two};
    const size_t two_size[] = {sizeof two};
    u32 *first = pack(1, empty_part, empty_size);
    u32 *second = pack(1, two_part, two_size);
    const void *clips[] = {first, second};
    const size_t clip_sizes[] = {first[2], second[2]};
    u32 *list = pack(2, clips, clip_sizes);

    use_section(0, list, list[3]);
    CHECK(Menu_GetTrackDuration() == 3.0f);
    free(list);
    free(second);
    free(first);
}

/* ---- keyframe tracks and letterbox ---- */

f32 g_trackSplineRangeScale = 0.0f;
f32 g_trackSplineOutputBounds[2] = {255.0f, 1.0f};
float g_trackLinearInterpolationConstants[2] = {1.0f, 1.0f};
float g_trackSmoothInterpolationConstants[2] = {3.0f, 1.0f};
void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale) {
    *out = (CVector3){in->x * scale, in->y * scale, in->z * scale};
}
void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x + b->x, a->y + b->y, a->z + b->z};
}

static void test_tracks(void) {
    static const s32 empty[2] = {0, 0};
    use_section(1, empty, sizeof empty);
    CHECK(Track_EvaluateTrackColor(NAN).x == 0.0f);
    CHECK(Track_EvaluateTrackOpacity(NAN) == 0.0f);
    use_section(3, empty, sizeof empty);
    CHECK(Track_EvaluateTrackScalar(NAN) == g_trackSplineOutputBounds[1]);

    struct {
        s32 word, count;
        f32 keys[2][5];
    } color = {0, 2, {{0, 0, 0, 0, 0.0f}, {1, 1, 1, 0, 1.0f}}};
    _Static_assert(sizeof color.keys[0] == sizeof(PositionKey), "position key");
    use_section(1, &color, sizeof color);
    const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; r++) {
        for (int frame = 0; frame <= rates[r]; frame++) {
            const f32 x = Track_EvaluateTrackColor((f32)frame / (f32)rates[r]).x;
            CHECK(x >= 0.0f && x <= 1.0f);
        }
    }
    CHECK(Track_EvaluateTrackColor(NAN).x == 0.0f);
    CHECK(Track_EvaluateTrackColor(INFINITY).x == 1.0f);
}

s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;
static int s_fills_outside;

void Hud_Fill(float left, float top, float right, float bottom, int r, int g, int b, int a) {
    (void)(r + g + b + a);
    if (!(left >= 0 && top >= 0 && right <= (float)g_hudReferenceViewportWidth &&
          bottom <= (float)g_hudReferenceViewportHeight && left <= right && top <= bottom)) {
        s_fills_outside++;
    }
}

static void test_letterbox(void) {
    const s32 sizes[][2] = {{0, 0}, {1, 1}, {1337, 777}, {419, 1999}};
    const f32 aspects[] = {0.0f, -0.0f, -1.0f, NAN, INFINITY, 16.0f / 9.0f};
    const f32 times[] = {NAN, -INFINITY, -0.1f, 0.5f, 1.1f, INFINITY};

    s_context.start = 0.0f;
    s_context.end = 1.0f;
    for (size_t s = 0; s < 4; s++) {
        g_hudReferenceViewportWidth = sizes[s][0];
        g_hudReferenceViewportHeight = sizes[s][1];
        for (size_t a = 0; a < 6; a++) {
            for (size_t t = 0; t < 6; t++) {
                s_context.spec.aspectRatio = aspects[a];
                s_context.time = times[t];
                Track_DrawLetterboxBands();
            }
        }
    }
    CHECK(s_fills_outside == 0);
}

/* ---- Controller Pak ---- */

enum { NOTE_PAGES = 2, NOTE_CAPACITY = NOTE_PAGES * 256 };

static PakDirectory s_directories[4];
void *g_controllerPakNoteLists = s_directories;
int g_controllerPakChannelStates[4];
int g_controllerPakChannelStatuses[4];
IN_ContStatus g_controllerQueryStatus[IN_PLAYERS];
u8 g_controllerPakFrontendState;
u8 g_controllerPakFilenameAlphabet[68] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ!\"#'*+,-./:=?@";
char g_pakReadScratchNoteName[] = "read";
char g_pakWriteScratchNoteName[] = "write";
void *g_pakCompanyCodeFixed = (void *)"RW";
void *g_pakCompanyCodes[8];
s8 g_languageIndex;

static u8 s_stored[NOTE_CAPACITY];
static int s_corrupt_reads;
static int s_note_exists;
static int s_cache_blocks;
static int s_cache_fails;

s32 Control_AcquireControllerLock(s32 lock) {
    return lock;
}
void Control_ReadControllerStates(void) {}
void Control_ReleasePakLock(void) {}
s32 Note_UpdateStatus(s32 channel);
int32_t IN_PfsInit(int player) {
    (void)player;
    return 0;
}
int32_t IN_PfsFileState(int player, int file_no, IN_PfsState *state) {
    (void)player;
    memset(state, 0, sizeof(NoteState));
    if (file_no != 0 || !s_note_exists) {
        return 5;
    }
    ((NoteState *)state)->file_size = NOTE_CAPACITY;
    return 0;
}
int32_t IN_PfsFreeBytes(int player, int32_t *bytes) {
    (void)player;
    *bytes = 0;
    return 0;
}
int32_t IN_PfsMotorProbe(int player) {
    (void)player;
    return 1;
}
int32_t IN_PfsAllocateFile(int player, uint16_t company, uint32_t game, const uint8_t *name,
                           const uint8_t *ext, int nbytes, int32_t *file_no) {
    (void)player;
    (void)company;
    (void)game;
    (void)name;
    (void)ext;
    if (nbytes > NOTE_CAPACITY) {
        return 7;
    }
    s_note_exists = 1;
    *file_no = 0;
    return 0;
}
int32_t IN_PfsReadWriteFile(int player, int32_t file_no, uint8_t write, int offset, int nbytes,
                            uint8_t *buffer) {
    (void)player;
    if (file_no != 0 || offset < 0 || nbytes < 0 || offset + nbytes > NOTE_CAPACITY) {
        return 5;
    }
    if (write) {
        memcpy(s_stored + offset, buffer, (size_t)nbytes);
    } else {
        memcpy(buffer, s_stored + offset, (size_t)nbytes);
        if (s_corrupt_reads > 0) {
            s_corrupt_reads--;
            buffer[0] = (uint8_t)(buffer[0] + 1u);
        }
    }
    return 0;
}
int32_t IN_PfsDeleteFile(int player, uint16_t company, uint32_t game, const uint8_t *name,
                         const uint8_t *ext) {
    (void)player;
    (void)company;
    (void)game;
    (void)name;
    (void)ext;
    s_note_exists = 0;
    return 0;
}
void **Cache_AllocateResource(s32 heap, s32 size, s32 flags, void *name) {
    (void)heap;
    (void)flags;
    (void)name;
    if (s_cache_fails) {
        return NULL;
    }
    void **handle = (void **)malloc(sizeof *handle);
    *handle = malloc((size_t)size);
    s_cache_blocks++;
    return handle;
}
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache;
    void **handle = (void **)resource;
    free(*handle);
    free((void *)handle);
    s_cache_blocks--;
}
void Cache_DrainAndCompactResources(s32 heap) {
    (void)heap;
}
s32 Cache_GetResourceActivityState(void) {
    return 1;
}
void Cache_SetResourceActivityState(unsigned int state) {
    (void)state;
}
s32 Defs_CompareMemory(void *a, void *b, s32 size) {
    return memcmp(a, b, (size_t)size);
}

static s32 save(s32 size, void *data) {
    u8 name[16] = "SAVE";
    u8 ext[4] = "A";
    u8 code[4] = {'N', 'R', 'W', 'E'};
    return Note_SaveNote(0, size, data, name, ext, code);
}

static void test_save_note(void) {
    g_controllerPakChannelStates[0] = 3;

    /* Exactly the caller's bytes are stored, the rest of the last page is zero. */
    u8 *data = malloc(300);
    memset(data, 0x5A, 300);
    memset(s_stored, 0xAA, sizeof s_stored);
    CHECK(save(300, data) == 0);
    CHECK(memcmp(s_stored, data, 300) == 0);
    int tail = 0;
    for (int i = 300; i < NOTE_CAPACITY; i++) {
        tail += s_stored[i];
    }
    CHECK(tail == 0);
    free(data);

    u8 page[256] = {1, 2, 3};
    s_corrupt_reads = 1;
    CHECK(save(256, page) == 0);
    CHECK(s_note_exists == 1);
    /* A note that never reads back is deleted, and the save says it failed. */
    s_corrupt_reads = INT_MAX;
    CHECK(save(256, page) == -1);
    CHECK(s_note_exists == 0);
    s_corrupt_reads = 0;
    CHECK(save(0, page) == -1);
    CHECK(save(INT_MAX, page) == -1);
    s_cache_fails = 1;
    CHECK(save(256, page) == -1);
    CHECK(Note_ReadNoteData(0, 0, page, 256) == -1);
    s_cache_fails = 0;
    CHECK(Note_ReadNoteData(0, -1, page, 256) == -1);
    CHECK(Note_ReadNoteData(0, 16, page, 256) == -1);
    CHECK(Note_ReadNoteData(0, 0, page, INT_MAX) == -1);
    CHECK(Note_ReadNoteData(4, 0, page, 256) == -2);
    CHECK(Note_GetStatus(-1) == -2 && Note_GetStatus(4) == -2);
    CHECK(Note_BytesToPakPages(UINT32_MAX) == 0x1000000u);
    CHECK(s_cache_blocks == 0);
}

/* ---- cheats, bits and character seats ---- */

Shared_Game g_gameSettings;
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = 0;
    return MOTECH_OK;
}
static signed char s_player_bytes[4 * 400];
signed char *ProfilePlayerBytes(void) {
    return s_player_bytes;
}
s32 Achieve_CountEarnedAchievements(s32 slot) {
    (void)slot;
    return 40;
}
void *g_characterSelectionMenu;

static void test_indices(void) {
    const int outside[] = {INT_MIN, -1, CHEAT_COUNT, 31, 32, INT_MAX};

    memset(s_player_bytes, 0, sizeof s_player_bytes);
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        Cheat_Set(outside[i], 1);
        CHECK(!Cheat_IsOn(outside[i]));
        CHECK(Cheat_Locked(outside[i]));
        CHECK(!Menu_PlayerIsChoosing(outside[i]));
    }
    CHECK(g_gameSettings.flags == 0);
    u8 bits[1] = {0};
    Menu_AssignBit(bits, -1, 1);
    Menu_AssignBit(bits, 7, 1);
    CHECK(bits[0] == 0x80);
    CHECK(Menu_TestBit(bits, -1) == 0 && Menu_TestBit(bits, INT_MIN) == 0);
    CHECK(Menu_CountPendingCharacterSelections() == 0);
}

int main(void) {
    test_item_references();
    test_splines();
    test_duration();
    test_tracks();
    test_letterbox();
    test_save_note();
    test_indices();
    if (s_failures != 0) {
        (void)fprintf(stderr, "%d checks failed\n", s_failures);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
