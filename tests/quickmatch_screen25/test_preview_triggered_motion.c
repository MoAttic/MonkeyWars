/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Arena previews spawn triggered movers (Arena 13 has them). Their dispatch table is data, but the update and transform
 * entries are callbacks: a word for a host function is a registered callback token, never a code address. */
#include <assert.h>
#include <string.h>
#include "TYPES.H"
#include "COMMON/REC.H"

extern void Triggered_InitializeMotionState(void *object, void *state);

s32 g_triggeredMotionDispatchTable;
char g_triggeredUpdateRomEntry, g_triggeredTransformRomEntry;
f32 k_triggeredInitialMotionScale = 1.0f;

/* The actor and its motion resource, zeroed: the definition word resolves to the resource. */
static _Alignas(16) unsigned char actor[0x1000];
static _Alignas(16) unsigned char resource[0x400];

void *n64c_guest_pointer(unsigned int word)
{
    (void)word;
    return resource;
}

unsigned int n64c_guest_word(const void *host)
{
    assert(host == &g_triggeredMotionDispatchTable);
    return 1;
}

unsigned int n64c_callback_register(void (*fn)(void))
{
    if (fn == (void (*)(void))&g_triggeredUpdateRomEntry) return 2;
    assert(fn == (void (*)(void))&g_triggeredTransformRomEntry);
    return 3;
}

int main(void)
{
    ActorMotionState motion;
    memset(&motion, 0, sizeof motion);
    Triggered_InitializeMotionState(actor, &motion);
    assert(motion.table.gword == 1 && motion.update.gword == 2 && motion.transform.gword == 3);
    return 0;
}
