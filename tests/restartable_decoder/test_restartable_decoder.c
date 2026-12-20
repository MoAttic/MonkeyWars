/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A decoder step that can be run again asks for its resources in a prefetch pass and changes nothing. The real
 * Gobjinst_PrefetchModel runs here with the cache faked. A resource that is not resident answers 0, and the pass must
 * stop there and keep only the handles it holds, so the run that follows the read asks again for the same keys in the
 * same order. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "n64c_guest_os.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Gobjinst_PrefetchModel(void *modelDirectory, s32 directoryBank, s32 modelIndex, void **pins, s32 *pinCount);

#define GUEST_BASE 0x80981000u
#define ARENA_BYTES 0x1000u
#define MODEL_INDEX 3
#define MODEL_KEY 5003
#define ANIMATION_KEY 7000
#define PACK_KEY 9000
#define PACK_SIZE 64

const char g_gameObjectAnimIndexText[18] = "anim object index";
const char s_animModelsIndexText[18] = "anim models index";
char g_gameObjectResetAnimInfoText = 'r';

static unsigned char g_arena[ARENA_BYTES];

void *n64c_guest_pointer(unsigned int word)
{
    if (word < GUEST_BASE || word - GUEST_BASE >= ARENA_BYTES) return NULL;
    return g_arena + (word - GUEST_BASE);
}
unsigned int n64c_guest_word(const void *host)
{
    const unsigned char *p = host;
    if (p < g_arena || p >= g_arena + ARENA_BYTES) return 0;
    return GUEST_BASE + (unsigned int)(p - g_arena);
}

/* The three handles a fully resident model answers with, and the ones this run answers. A slot of 0 is a miss. */
#define SLOT_MODEL 0x000
#define SLOT_DIRECTORY 0x100
#define SLOT_COUNTED 0x040
#define SLOT_PACK 0x080
static void *answer_model, *answer_counted, *answer_pack;

typedef struct Request {
    u32 key, size, direct;
    int tagged;
} Request;
static Request requests[8];
static int request_count;
static int counted_keys[4], counted_count;

void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, s32 owner, void *tag, const char *spare, u32 direct)
{
    (void)unused; (void)source; (void)mode; (void)owner; (void)spare;
    requests[request_count].key = key;
    requests[request_count].size = size;
    requests[request_count].direct = direct;
    requests[request_count].tagged = tag != NULL;
    request_count++;
    return key == MODEL_KEY ? answer_model : answer_pack;
}
void **Cache_RequestWordCountedResource(s32 unused, void **handle, s32 key, void *tag, s32 direct)
{
    (void)unused; (void)handle; (void)tag; (void)direct;
    counted_keys[counted_count++] = key;
    return answer_counted;
}
s32 SetN64_GetDirectoryEntry(s32 *directory, s32 bank, s32 index)
{
    (void)directory; (void)bank;
    return index == 1 ? ANIMATION_KEY : 5000 + index;
}
s32 SetN64_LocatePackSection(void *entry, s32 key, s32 section, s32 *flags)
{
    (void)entry; (void)key; (void)section;
    *flags = PACK_SIZE;
    return PACK_KEY;
}

static void arrange(int model, int counted, int pack)
{
    N64cGuestPtr *handle = (N64cGuestPtr *)(g_arena + SLOT_MODEL);
    handle->gword = GUEST_BASE + SLOT_DIRECTORY;
    answer_model = model ? (void *)handle : NULL;
    answer_counted = counted ? (void *)(g_arena + SLOT_COUNTED) : NULL;
    answer_pack = pack ? (void *)(g_arena + SLOT_PACK) : NULL;
    request_count = 0;
    counted_count = 0;
}

int main(void)
{
    void *pins[8];
    s32 pinCount;
    s32 directory[4] = {0};

    /* Everything resident: three pins in the order the load asks, with the keys, sizes and no wait the load uses. */
    arrange(1, 1, 1);
    pinCount = 0;
    Gobjinst_PrefetchModel(directory, 0, MODEL_INDEX, pins, &pinCount);
    assert(pinCount == 3);
    assert(pins[0] == answer_model && pins[1] == answer_counted && pins[2] == answer_pack);
    assert(request_count == 2);
    assert(requests[0].key == MODEL_KEY && requests[0].size == 24 && requests[0].direct == 1 && !requests[0].tagged);
    assert(requests[1].key == PACK_KEY && requests[1].size == PACK_SIZE && requests[1].direct == 1 && !requests[1].tagged);
    assert(counted_count == 1 && counted_keys[0] == ANIMATION_KEY);

    /* The model is not resident: the pass stops at once, holds nothing and asks for nothing else. */
    arrange(0, 1, 1);
    pinCount = 0;
    Gobjinst_PrefetchModel(directory, 0, MODEL_INDEX, pins, &pinCount);
    assert(pinCount == 0);
    assert(request_count == 1 && counted_count == 0);

    /* The pack is not resident: the two handles held are kept for the caller to unlock, and the same keys go out again. */
    arrange(1, 1, 0);
    pinCount = 0;
    Gobjinst_PrefetchModel(directory, 0, MODEL_INDEX, pins, &pinCount);
    assert(pinCount == 2);
    assert(pins[0] == answer_model && pins[1] == answer_counted);
    assert(request_count == 2 && requests[1].key == PACK_KEY);

    /* The animation count is not resident: that pin is skipped and the pack is still asked for. */
    arrange(1, 0, 1);
    pinCount = 0;
    Gobjinst_PrefetchModel(directory, 0, MODEL_INDEX, pins, &pinCount);
    assert(pinCount == 2);
    assert(pins[0] == answer_model && pins[1] == answer_pack);

    /* A later pass appends to the pins it is given and does not clear them. */
    arrange(1, 1, 1);
    pinCount = 1;
    Gobjinst_PrefetchModel(directory, 0, MODEL_INDEX, pins, &pinCount);
    assert(pinCount == 4);

    printf("restartable decoder: prefetch pass keeps held handles and stops at a miss\n");
    return 0;
}
