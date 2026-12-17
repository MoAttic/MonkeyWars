/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Compile-time 32-bit RDRAM layout verification for core OS, scheduler,
 * intrusive list, and resource records, plus 64-bit runtime verification of
 * 4-byte guest OSMesgQueue and OSPfs queue bridge. */
#include "TYPES.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/RESOURCE_CACHE.H"
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>

/* Core OS and intrusive-list record layouts match N64/i386 byte-for-byte. */
_Static_assert(sizeof(OSMesg) == 4, "OSMesg must be 4 bytes in RDRAM");
_Static_assert(sizeof(OSMesgQueue) == 24, "OSMesgQueue must be 24 bytes");
_Static_assert(offsetof(OSMesgQueue, mtqueue) == 0, "OSMesgQueue.mtqueue at 0");
_Static_assert(offsetof(OSMesgQueue, fullqueue) == 4, "OSMesgQueue.fullqueue at 4");
_Static_assert(offsetof(OSMesgQueue, validCount) == 8, "OSMesgQueue.validCount at 8");
_Static_assert(offsetof(OSMesgQueue, first) == 12, "OSMesgQueue.first at 12");
_Static_assert(offsetof(OSMesgQueue, msgCount) == 16, "OSMesgQueue.msgCount at 16");
_Static_assert(offsetof(OSMesgQueue, msg) == 20, "OSMesgQueue.msg at 20");

_Static_assert(sizeof(IntrusiveList) == 20, "IntrusiveList must be 20 bytes");
_Static_assert(offsetof(IntrusiveList, head) == 0, "IntrusiveList.head at 0");
_Static_assert(offsetof(IntrusiveList, tail) == 4, "IntrusiveList.tail at 4");
_Static_assert(offsetof(IntrusiveList, prevOffset) == 8, "IntrusiveList.prevOffset at 8");
_Static_assert(offsetof(IntrusiveList, nextOffset) == 12, "IntrusiveList.nextOffset at 12");
_Static_assert(offsetof(IntrusiveList, count) == 16, "IntrusiveList.count at 16");

_Static_assert(sizeof(OSPfs) == 0x68, "OSPfs must be 0x68 bytes");
_Static_assert(offsetof(OSPfs, queue) == 0x04, "OSPfs.queue at 0x04");
_Static_assert(offsetof(OSPfs, channel) == 0x08, "OSPfs.channel at 0x08");
_Static_assert(offsetof(OSPfs, id) == 0x0C, "OSPfs.id at 0x0C");

_Static_assert(sizeof(CartridgeReadWorker) == 20624, "CartridgeReadWorker must be 20624 bytes");
_Static_assert(sizeof(Frame) == 320, "Frame must be 320 bytes");
_Static_assert(sizeof(Display) == 964, "Display must be 964 bytes");
_Static_assert(sizeof(struct ResMgr) == 3108, "ResMgr must be 3108 bytes");

#if __SIZEOF_POINTER__ > 4
#define N64C_GUEST_KSEG0 0x80000000u
typedef struct {
    u32 rdram_bytes, rom_bytes, video_clock_hz;
} N64cMemoryConfig;
extern int n64c_memory_open(const N64cMemoryConfig *config);
extern void n64c_memory_close(void);
extern void *n64c_memory_ram(u32 physical, u32 bytes);
extern void n64c_sched_reset(void);
extern int n64c_pi_open(const char *path);
#endif

int main(void) {
#if __SIZEOF_POINTER__ > 4
    N64cMemoryConfig cfg = {0x400000, 0x1000, 48681812};
    unsigned char *ram;
    OSMesgQueue *mq;
    OSMesg *slots;
    OSMesg out_buf[2];
    unsigned char *payload;

    n64c_pi_open("/dev/zero");
    assert(n64c_memory_open(&cfg));
    n64c_sched_reset();
    ram = n64c_memory_ram(0, cfg.rdram_bytes);
    mq = (OSMesgQueue *)(ram + 0x1000);
    slots = (OSMesg *)(ram + 0x1100);
    payload = ram + 0x1200;

    memset(mq, 0, sizeof(*mq));
    memset(slots, 0, sizeof(OSMesg) * 4);
    osCreateMesgQueue(mq, slots, 4);
    assert(mq->msgCount == 4);
    assert(mq->validCount == 0);
    assert(GUEST_PTR(mq->msg, OSMesg *) == slots);

    assert(osSendMesg(mq, GUEST_WORD(OSMesg, payload), 0) == 0);
    assert(osSendMesg(mq, (OSMesg)0x12345678u, 0) == 0);
    assert(mq->validCount == 2);

    /* Receiving writes exactly 4 bytes (must not clobber adjacent out_buf[1]). */
    out_buf[0] = 0;
    out_buf[1] = (OSMesg)0xA5A5A5A5u;
    assert(osRecvMesg(mq, &out_buf[0], 0) == 0);
    assert((u32)out_buf[0] == N64C_GUEST_KSEG0 + 0x1200u);
    assert((u32)out_buf[1] == 0xA5A5A5A5u);
    assert(GUEST_PTR(out_buf[0], unsigned char *) == payload);

    assert(osRecvMesg(mq, &out_buf[0], 0) == 0);
    assert((u32)out_buf[0] == 0x12345678u);
    assert((u32)out_buf[1] == 0xA5A5A5A5u);
    assert(mq->validCount == 0);

    /* Stack-local 24-byte guest OSMesgQueue and pinned host pointer round-trip. */
    {
        struct { OSMesgQueue q; u32 guard; } stack_q;
        OSMesg stack_slot = 0;
        OSMesg got = 0;
        u32 pin;
        stack_q.guard = 0xDEADBEEFu;
        pin = n64c_guest_pin(&stack_q.q);
        assert(pin != 0);
        assert(GUEST_WORD(u32, &stack_q.q) == pin);
        assert(GUEST_PTR(pin, OSMesgQueue *) == &stack_q.q);
        osCreateMesgQueue(&stack_q.q, &stack_slot, 1);
        assert(stack_q.guard == 0xDEADBEEFu);
        assert(osSendMesg(GUEST_PTR(pin, OSMesgQueue *), (OSMesg)0xCAFEBABEu, 0) == 0);
        assert(osRecvMesg(&stack_q.q, &got, 0) == 0);
        assert((u32)got == 0xCAFEBABEu);
        n64c_guest_unpin(pin);
        assert(GUEST_WORD(u32, &stack_q.q) == 0);
        assert(GUEST_PTR(pin, void *) == NULL);
    }

    n64c_sched_reset();
    n64c_memory_close();
#endif
    return 0;
}
