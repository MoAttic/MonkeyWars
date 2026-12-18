/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_cmdstream.h"
#include "../test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TICKS = 3600, FLUSH = 4000, WINDOW = 4096 };

static uint32_t Rand(uint32_t *seed) {
    *seed = *seed * 1664525u + 1013904223u;
    return *seed >> 8;
}

/* The command of one tick: bytes the receiver can check without a copy of the sender. */
static void Command(uint64_t tick, size_t size, uint8_t *to) {
    for (size_t i = 0; i < size; ++i)
        to[i] = (uint8_t)(tick * 31u + i * 7u + (tick >> 8));
}

typedef struct {
    uint64_t due;
    size_t size;
    uint8_t *bytes;
} Parcel;

typedef struct {
    Parcel *parcels;
    size_t count, cap;
    uint32_t loss, duplicate, delay; /* percent lost, percent sent twice, most ticks of delay */
    uint32_t seed;
} Link;

static void LinkSend(Link *link, uint64_t now, const void *bytes, size_t size) {
    const uint32_t copies = Rand(&link->seed) % 100 < link->duplicate ? 2 : 1;
    for (uint32_t c = 0; c < copies; ++c) {
        if (Rand(&link->seed) % 100 < link->loss)
            continue;
        if (link->count == link->cap) {
            link->cap = link->cap ? link->cap * 2 : 64;
            link->parcels = realloc(link->parcels, link->cap * sizeof *link->parcels);
            Test_Check(link->parcels != NULL, "link memory");
        }
        Parcel *parcel = &link->parcels[link->count++];
        parcel->due = now + Rand(&link->seed) % (link->delay + 1);
        parcel->size = size;
        parcel->bytes = malloc(size);
        Test_Check(parcel->bytes != NULL, "parcel memory");
        memcpy(parcel->bytes, bytes, size);
    }
}

/* Takes one parcel due by now, in no promised order. */
static bool LinkTake(Link *link, uint64_t now, Parcel *got) {
    for (size_t i = 0; i < link->count; ++i)
        if (link->parcels[i].due <= now) {
            *got = link->parcels[i];
            link->parcels[i] = link->parcels[--link->count];
            return true;
        }
    return false;
}

static void LinkFree(Link *link) {
    for (size_t i = 0; i < link->count; ++i)
        free(link->parcels[i].bytes);
    free(link->parcels);
}

typedef struct {
    uint64_t delivered, max_unacked, packets, bytes;
} Result;

/* Runs the whole exchange: a command a tick for TICKS ticks, then FLUSH ticks of repair. Every command must reach the
 * receiver once, in tick order, with its own bytes. */
static Result Run(size_t command_size, uint32_t loss, uint32_t duplicate, uint32_t delay, uint32_t seed) {
    Com_CmdOut out;
    Com_CmdIn in;
    Test_Check(Com_CmdOutInit(&out, command_size, 100), "out init");
    Test_Check(Com_CmdInInit(&in, command_size, WINDOW, 100), "in init");
    Link forward = {.loss = loss, .duplicate = duplicate, .delay = delay, .seed = seed};
    Link back = {.loss = loss, .duplicate = duplicate, .delay = delay, .seed = seed ^ 0x5a5a5a5au};
    uint8_t *command = malloc(command_size), *expect = malloc(command_size);
    Test_Check(command && expect, "command memory");
    Result result = {0};
    uint64_t pushed = 0;
    for (uint64_t now = 0; now < TICKS + FLUSH; ++now) {
        if (now < TICKS) {
            Command(100 + now, command_size, command);
            Test_Check(Com_CmdOutPush(&out, 100 + now, command), "push");
            pushed++;
        }
        if (out.count) {
            const size_t size = Com_CmdOutPacketSize(&out);
            uint8_t *packet = malloc(size);
            Test_Check(packet && Com_CmdOutWrite(&out, packet, size) == size, "write");
            LinkSend(&forward, now, packet, size);
            result.packets++;
            result.bytes += size;
            free(packet);
        }
        if (out.count > result.max_unacked)
            result.max_unacked = out.count;
        Parcel parcel;
        while (LinkTake(&forward, now, &parcel)) {
            Test_Check(Com_CmdInRead(&in, parcel.bytes, parcel.size), "read");
            free(parcel.bytes);
        }
        while (Com_CmdInPop(&in, command)) {
            Command(100 + result.delivered, command_size, expect);
            Test_Check(!memcmp(command, expect, command_size), "command bytes and order");
            result.delivered++;
        }
        uint8_t ack[COM_CMD_ACK_SIZE];
        Test_Check(Com_CmdInWriteAck(&in, ack, sizeof ack) == sizeof ack, "ack write");
        LinkSend(&back, now, ack, sizeof ack);
        while (LinkTake(&back, now, &parcel)) {
            Test_Check(Com_CmdOutReadAck(&out, parcel.bytes, parcel.size), "ack read");
            free(parcel.bytes);
        }
    }
    Test_Check(result.delivered == pushed, "every command arrived once");
    Test_Check(Com_CmdInNext(&in) == 100 + pushed, "ack is the next tick");
    Test_Check(out.count == 0, "everything acknowledged");
    LinkFree(&forward);
    LinkFree(&back);
    free(command);
    free(expect);
    Com_CmdOutClose(&out);
    Com_CmdInClose(&in);
    return result;
}

static void TestLossyLinks(void) {
    static const size_t sizes[] = {1, 24, 1000};
    static const uint32_t loss[] = {0, 10, 30, 60};
    for (size_t s = 0; s < 3; ++s)
        for (size_t l = 0; l < 4; ++l) {
            const Result r = Run(sizes[s], loss[l], 20, 6, 1234u + (uint32_t)(s * 7 + l));
            printf("cmdstream size=%zu loss=%u%% dup=20%% delay<=6: delivered=%llu max_unacked=%llu packets=%llu bytes=%llu\n",
                   sizes[s], loss[l], (unsigned long long)r.delivered, (unsigned long long)r.max_unacked,
                   (unsigned long long)r.packets, (unsigned long long)r.bytes);
            Test_Check(r.max_unacked < TICKS / 4, "unacknowledged commands stay a small part of the match");
        }
}

static size_t Packet(uint8_t *to, uint64_t first, uint32_t count, size_t size) {
    for (int i = 0; i < 8; ++i)
        to[i] = (uint8_t)(first >> (8 * i));
    for (int i = 0; i < 4; ++i)
        to[8 + i] = (uint8_t)(count >> (8 * i));
    for (uint32_t c = 0; c < count; ++c)
        Command(first + c, size, to + COM_CMD_HEADER_SIZE + c * size);
    return COM_CMD_HEADER_SIZE + count * size;
}

static void TestReceiver(void) {
    uint8_t packet[256], command[4], expect[4];
    Com_CmdIn in;
    Test_Check(!Com_CmdInInit(&in, 0, 8, 0) && !Com_CmdInInit(&in, 4, 0, 0), "zero size and window refused");
    Test_Check(Com_CmdInInit(&in, 4, 8, 10), "init");
    Test_Check(!Com_CmdInPop(&in, command), "nothing to hand out");
    /* A gap: ticks 12 and 13 come first, tick 10 and 11 later in one packet. */
    size_t n = Packet(packet, 12, 2, 4);
    Test_Check(Com_CmdInRead(&in, packet, n) && !Com_CmdInPop(&in, command), "a gap holds the rest back");
    n = Packet(packet, 10, 2, 4);
    Test_Check(Com_CmdInRead(&in, packet, n), "fill the gap");
    for (uint64_t t = 10; t < 14; ++t) {
        Test_Check(Com_CmdInPop(&in, command), "pop in order");
        Command(t, 4, expect);
        Test_Check(!memcmp(command, expect, 4), "bytes of the tick");
    }
    Test_Check(!Com_CmdInPop(&in, command) && Com_CmdInNext(&in) == 14, "next is 14");
    /* A duplicate of handed out ticks changes nothing. */
    n = Packet(packet, 10, 4, 4);
    Test_Check(Com_CmdInRead(&in, packet, n) && !Com_CmdInPop(&in, command) && Com_CmdInNext(&in) == 14, "old ticks skipped");
    /* A packet far past the window is skipped whole and takes no memory. */
    n = Packet(packet, 14 + 100, 3, 4);
    Test_Check(Com_CmdInRead(&in, packet, n) && in.cap < 16, "past the window");
    /* Malformed: short header, count that does not match the bytes, a count that would overflow. */
    Test_Check(!Com_CmdInRead(&in, packet, 5), "short");
    n = Packet(packet, 14, 2, 4);
    Test_Check(!Com_CmdInRead(&in, packet, n - 1) && !Com_CmdInRead(&in, packet, n + 4), "size and count disagree");
    memset(packet + 8, 0xff, 4);
    Test_Check(!Com_CmdInRead(&in, packet, n), "huge count");
    Test_Check(Com_CmdInNext(&in) == 14 && !Com_CmdInPop(&in, command), "a refused packet took nothing");
    Com_CmdInClose(&in);
}

static void TestSender(void) {
    Com_CmdOut out;
    uint8_t command[4] = {1, 2, 3, 4}, packet[256];
    Test_Check(!Com_CmdOutInit(&out, 0, 0), "zero size refused");
    Test_Check(Com_CmdOutInit(&out, 4, 5), "init");
    Test_Check(!Com_CmdOutPush(&out, 6, command), "a skipped tick is refused");
    for (uint64_t t = 5; t < 9; ++t)
        Test_Check(Com_CmdOutPush(&out, t, command), "push");
    Test_Check(Com_CmdOutPacketSize(&out) == COM_CMD_HEADER_SIZE + 16, "packet size");
    Test_Check(Com_CmdOutWrite(&out, packet, COM_CMD_HEADER_SIZE + 15) == 0, "small buffer");
    Test_Check(!Com_CmdOutAck(&out, 10), "ack beyond what was sent");
    Test_Check(Com_CmdOutAck(&out, 7) && out.count == 2 && out.base == 7, "ack drops the old");
    Test_Check(Com_CmdOutAck(&out, 6) && out.count == 2, "an old ack changes nothing");
    Test_Check(Com_CmdOutAck(&out, 9) && out.count == 0, "ack of all");
    Test_Check(Com_CmdOutPush(&out, 9, command), "push after a full ack");
    uint8_t ack[COM_CMD_ACK_SIZE - 1] = {0};
    Test_Check(!Com_CmdOutReadAck(&out, ack, sizeof ack), "short ack");
    Com_CmdOutClose(&out);
}

int main(void) {
    TestSender();
    TestReceiver();
    TestLossyLinks();
    return 0;
}
