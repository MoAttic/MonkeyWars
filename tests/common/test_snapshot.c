/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sim_arena.h"
#include "qcommon/com_rollback.h"
#include "qcommon/com_snapshot.h"
#include "../test_check.h"
#include <stdio.h>
#include <string.h>

enum { TICKS = 3600, PLAYERS = 32, TRACE_SEED = 7, ARENA_SEED = 11, DEPTH = 64, KEEP = 64 };

static uint32_t Rand(uint32_t *seed) {
    *seed = *seed * 1664525u + 1013904223u;
    return *seed >> 8;
}

/* One direction of a lossy link: loss and duplicate percent, up to `delay` ticks late, delivered in no promised order. */
typedef struct {
    struct Parcel {
        uint64_t due;
        size_t size;
        uint8_t *bytes;
    } *parcels;
    size_t count, cap;
    uint32_t loss, duplicate, delay, seed;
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
        struct Parcel *parcel = &link->parcels[link->count++];
        parcel->due = now + Rand(&link->seed) % (link->delay + 1);
        parcel->size = size;
        parcel->bytes = malloc(size ? size : 1);
        Test_Check(parcel->bytes != NULL, "parcel memory");
        memcpy(parcel->bytes, bytes, size);
    }
}

static bool LinkTake(Link *link, uint64_t now, struct Parcel *got) {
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

/* A state of `size` bytes with a few bytes changed per tick, so a delta is a small part of it. */
static void Mutate(uint8_t *state, size_t size, uint32_t *seed, uint32_t edits) {
    for (uint32_t e = 0; e < edits && size; ++e)
        state[Rand(seed) % size] = (uint8_t)Rand(seed);
}

static void TestDeltaIsSmall(void) {
    enum { SIZE = 1 << 20 };
    uint8_t *state = calloc(SIZE, 1);
    Test_Check(state != NULL, "state memory");
    Com_SnapSender sender;
    Com_SnapReceiver receiver;
    Test_Check(Com_SnapSenderInit(&sender, 4) && Com_SnapReceiverInit(&receiver, 4), "init");
    uint32_t seed = 5;
    size_t packet_size = 0;
    const uint8_t *packet = Com_SnapSenderPack(&sender, 1, state, SIZE, &packet_size);
    Test_Check(packet && packet_size > SIZE, "the first snapshot is whole");
    Test_Check(Com_SnapReceiverApply(&receiver, packet, packet_size), "apply the whole one");
    Test_Check(Com_SnapSenderAck(&sender, 1), "ack");
    Mutate(state, SIZE, &seed, 3);
    packet = Com_SnapSenderPack(&sender, 2, state, SIZE, &packet_size);
    Test_Check(packet && packet_size < 64, "three changed bytes of a megabyte take a few bytes");
    printf("snapshot: 1 MiB state, 3 bytes changed: whole %d bytes, delta %zu bytes\n", SIZE, packet_size);
    Test_Check(Com_SnapReceiverApply(&receiver, packet, packet_size), "apply the delta");
    uint64_t tick;
    size_t size;
    const uint8_t *newest = Com_SnapReceiverNewest(&receiver, &tick, &size);
    Test_Check(newest && tick == 2 && size == SIZE && !memcmp(newest, state, SIZE), "the delta rebuilds the state");
    Com_SnapSenderClose(&sender);
    Com_SnapReceiverClose(&receiver);
    free(state);
}

static void TestSizeChanges(void) {
    static const size_t sizes[] = {100, 200, 50, 0, 70, 70};
    Com_SnapSender sender;
    Com_SnapReceiver receiver;
    Test_Check(Com_SnapSenderInit(&sender, 4) && Com_SnapReceiverInit(&receiver, 4), "init");
    uint8_t state[256] = {0};
    uint32_t seed = 9;
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        Mutate(state, sizes[i], &seed, 20);
        size_t n;
        const uint8_t *packet = Com_SnapSenderPack(&sender, i + 1, state, sizes[i], &n);
        Test_Check(packet && Com_SnapReceiverApply(&receiver, packet, n), "apply");
        uint64_t tick;
        size_t size;
        const uint8_t *newest = Com_SnapReceiverNewest(&receiver, &tick, &size);
        Test_Check(newest && tick == i + 1 && size == sizes[i] && !memcmp(newest, state, size), "state of the new size");
        Test_Check(Com_SnapSenderAck(&sender, i + 1), "ack");
    }
    Com_SnapSenderClose(&sender);
    Com_SnapReceiverClose(&receiver);
}

static void TestRefusals(void) {
    Com_SnapSender sender;
    Com_SnapReceiver receiver;
    Test_Check(!Com_SnapSenderInit(&sender, 0) && !Com_SnapReceiverInit(&receiver, 0), "zero keep refused");
    Test_Check(Com_SnapSenderInit(&sender, 4) && Com_SnapReceiverInit(&receiver, 4), "init");
    uint8_t state[64] = {1, 2, 3};
    size_t n;
    const uint8_t *whole = Com_SnapSenderPack(&sender, 1, state, sizeof state, &n);
    uint8_t whole_copy[256];
    memcpy(whole_copy, whole, n);
    Test_Check(Com_SnapSenderAck(&sender, 1) && !Com_SnapSenderAck(&sender, 9), "ack only what was sent");
    state[10] = 99;
    size_t m;
    const uint8_t *delta = Com_SnapSenderPack(&sender, 2, state, sizeof state, &m);
    uint8_t delta_copy[256];
    memcpy(delta_copy, delta, m);
    Test_Check(!Com_SnapReceiverApply(&receiver, delta_copy, m), "a delta with no baseline is refused");
    Test_Check(Com_SnapReceiverNewest(&receiver, &(uint64_t){0}, &(size_t){0}) == NULL, "nothing taken");
    Test_Check(Com_SnapReceiverApply(&receiver, whole_copy, n), "the whole one");
    Test_Check(Com_SnapReceiverApply(&receiver, delta_copy, m), "then the delta");
    Test_Check(Com_SnapReceiverApply(&receiver, whole_copy, n), "an old one is accepted");
    uint64_t tick;
    size_t size;
    Test_Check(Com_SnapReceiverNewest(&receiver, &tick, &size) && tick == 2, "and ignored");
    uint8_t ack[COM_SNAP_ACK_SIZE];
    Test_Check(Com_SnapReceiverWriteAck(&receiver, ack, sizeof ack) == sizeof ack, "ack bytes");
    Test_Check(!Com_SnapSenderReadAck(&sender, ack, 3), "a short ack is refused");
    /* Bad packets: every one refused, the held state untouched. */
    uint8_t bad[256] = {0};
    memcpy(bad, delta_copy, m);
    Test_Check(!Com_SnapReceiverApply(&receiver, bad, 5), "short");
    Test_Check(!Com_SnapReceiverApply(&receiver, bad, m - 1), "cut delta");
    bad[0] = 7;
    Test_Check(!Com_SnapReceiverApply(&receiver, bad, m), "unknown kind");
    memcpy(bad, whole_copy, n);
    Test_Check(!Com_SnapReceiverApply(&receiver, bad, n - 1) && !Com_SnapReceiverApply(&receiver, bad, n + 1),
               "whole state of the wrong length");
    memcpy(bad, delta_copy, m);
    bad[1 + 8 + 8] = 0x7f; /* size 127 with a 64 byte baseline: bytes past it would have to come in the packet */
    Test_Check(!Com_SnapReceiverApply(&receiver, bad, m), "a size the packet does not carry");
    memcpy(bad, delta_copy, m);
    bad[1 + 8 + 8 + 1] = 0x7f; /* a run that starts past the end */
    Test_Check(!Com_SnapReceiverApply(&receiver, bad, m), "a run past the end");
    const uint8_t *held = Com_SnapReceiverNewest(&receiver, &tick, &size);
    Test_Check(held && tick == 2 && size == sizeof state && !memcmp(held, state, size), "refused packets changed nothing");
    Com_SnapSenderClose(&sender);
    Com_SnapReceiverClose(&receiver);
}

static void TestKeepBoundsMemory(void) {
    Com_SnapSender sender;
    Test_Check(Com_SnapSenderInit(&sender, 5), "init");
    uint8_t state[32] = {0};
    for (uint64_t t = 1; t <= 1000; ++t) {
        size_t n;
        state[t % sizeof state]++;
        Test_Check(Com_SnapSenderPack(&sender, t, state, sizeof state, &n) != NULL, "pack");
        Test_Check(sender.sent.count <= 5, "a client that never acknowledges holds the server to keep states");
    }
    Com_SnapSenderClose(&sender);
}

/* Random states over a lossy link both ways: every snapshot the client applies equals the server's state of its tick. */
static void TestLossyExchange(void) {
    enum { SIZE = 3000, ROUNDS = 4000 };
    static uint8_t history[ROUNDS + 1][SIZE];
    uint8_t state[SIZE] = {0};
    Com_SnapSender sender;
    Com_SnapReceiver receiver;
    Test_Check(Com_SnapSenderInit(&sender, KEEP) && Com_SnapReceiverInit(&receiver, KEEP), "init");
    Link forward = {.loss = 35, .duplicate = 20, .delay = 6, .seed = 77}, back = {.loss = 35, .duplicate = 20, .delay = 6, .seed = 78};
    uint32_t seed = 3;
    uint64_t applied = 0, refused = 0, delta_bytes = 0, whole_bytes = 0;
    for (uint64_t now = 1; now <= ROUNDS; ++now) {
        Mutate(state, SIZE, &seed, 40);
        memcpy(history[now], state, SIZE);
        size_t n;
        const uint8_t *packet = Com_SnapSenderPack(&sender, now, state, SIZE, &n);
        Test_Check(packet != NULL, "pack");
        if (packet[0] == 1)
            delta_bytes += n;
        else
            whole_bytes += n;
        LinkSend(&forward, now, packet, n);
        struct Parcel parcel;
        while (LinkTake(&forward, now, &parcel)) {
            if (Com_SnapReceiverApply(&receiver, parcel.bytes, parcel.size))
                applied++;
            else
                refused++;
            free(parcel.bytes);
            uint64_t tick;
            size_t size;
            const uint8_t *newest = Com_SnapReceiverNewest(&receiver, &tick, &size);
            if (newest)
                Test_Check(size == SIZE && !memcmp(newest, history[tick], SIZE), "applied state equals the server's");
        }
        uint8_t ack[COM_SNAP_ACK_SIZE];
        if (Com_SnapReceiverWriteAck(&receiver, ack, sizeof ack))
            LinkSend(&back, now, ack, sizeof ack);
        while (LinkTake(&back, now, &parcel)) {
            (void)Com_SnapSenderReadAck(&sender, parcel.bytes, parcel.size);
            free(parcel.bytes);
        }
    }
    printf("snapshot: 3000 byte state, 35%% loss both ways: %llu applied, %llu refused, delta bytes %llu, whole bytes %llu\n",
           (unsigned long long)applied, (unsigned long long)refused, (unsigned long long)delta_bytes,
           (unsigned long long)whole_bytes);
    Test_Check(applied > ROUNDS / 2, "most snapshots got through");
    Test_Check(delta_bytes + whole_bytes < (uint64_t)ROUNDS * SIZE, "deltas sent less than whole states would have");
    LinkFree(&forward);
    LinkFree(&back);
    Com_SnapSenderClose(&sender);
    Com_SnapReceiverClose(&receiver);
}

/* Prediction: the client runs ahead on its own commands, guessing the other seats, and each server snapshot that arrives
 * puts it back on the server's state and replays the ticks it already predicted. */
typedef struct {
    uint32_t players;
    uint64_t known; /* the newest tick whose commands of every seat the client has */
} Client;

static void ClientCommand(void *context, uint64_t tick, void *command) {
    const Client *client = context;
    ArenaCommand *commands = command;
    for (uint32_t seat = 0; seat < client->players; ++seat)
        commands[seat] = Arena_TraceCommand(TRACE_SEED, seat == 0 || tick <= client->known ? tick : client->known, seat);
}

static void StepFn(void *context, uint64_t tick, const void *command, void *state) {
    (void)context;
    (void)tick;
    Arena_Step(state, command);
}

static bool OpenSim(Com_Sim *sim, Client *client) {
    ArenaState *initial = Arena_New(client->players, ARENA_SEED);
    if (!initial)
        return false;
    const Com_SimConfig config = {.rate_num = 60, .rate_den = 1, .budget = 32, .state_size = Arena_StateSize(client->players),
                                  .command_size = client->players * sizeof(ArenaCommand), .command = ClientCommand,
                                  .step = StepFn, .context = client};
    const bool opened = Com_SimInit(sim, &config, initial);
    free(initial);
    return opened;
}

static void TestPrediction(void) {
    static uint64_t truth[TICKS + 1];
    Client server_side = {.players = PLAYERS, .known = UINT64_MAX};
    Com_Sim server;
    Test_Check(OpenSim(&server, &server_side), "open the server");
    truth[0] = Arena_Hash(server.current);
    Client client_side = {.players = PLAYERS};
    Com_Sim client;
    Com_Rollback rb;
    Test_Check(OpenSim(&client, &client_side) && Com_RollbackInit(&rb, &client, DEPTH), "open the client");
    Com_SnapSender sender;
    Com_SnapReceiver receiver;
    Test_Check(Com_SnapSenderInit(&sender, KEEP) && Com_SnapReceiverInit(&receiver, KEEP), "snapshot init");
    Link forward = {.loss = 30, .duplicate = 15, .delay = 5, .seed = 21}, back = {.loss = 30, .duplicate = 15, .delay = 5, .seed = 22};
    uint64_t corrections = 0, differed = 0, last = 0, delta_bytes = 0, whole_bytes = 0, replayed = 0;
    bool have_last = false;
    for (uint64_t now = 1; now <= TICKS; ++now) {
        Com_SimStep(&server);
        truth[now] = Arena_Hash(server.current);
        Com_RollbackStep(&rb);
        if (now % 2 == 0) {
            size_t n;
            const uint8_t *packet = Com_SnapSenderPack(&sender, server.tick, server.current, server.config.state_size, &n);
            Test_Check(packet != NULL, "pack");
            if (packet[0] == 1)
                delta_bytes += n;
            else
                whole_bytes += n;
            LinkSend(&forward, now, packet, n);
        }
        struct Parcel parcel;
        while (LinkTake(&forward, now, &parcel)) {
            (void)Com_SnapReceiverApply(&receiver, parcel.bytes, parcel.size);
            free(parcel.bytes);
        }
        uint64_t tick;
        size_t size;
        const uint8_t *newest = Com_SnapReceiverNewest(&receiver, &tick, &size);
        if (newest && (!have_last || tick > last) && tick <= client.tick) {
            const uint64_t ahead = client.tick;
            client_side.known = tick;
            Test_Check(Com_RollbackAuthority(&rb, tick, newest), "authority");
            Test_Check(Arena_Hash(client.current) == truth[tick], "after the snapshot the client is on the server's state");
            replayed += Com_RollbackResim(&rb, ahead);
            Test_Check(client.tick == ahead, "the client is back at its own tick");
            last = tick;
            have_last = true;
            corrections++;
        }
        if (Arena_Hash(client.current) != truth[client.tick])
            differed++;
        uint8_t ack[COM_SNAP_ACK_SIZE];
        if (Com_SnapReceiverWriteAck(&receiver, ack, sizeof ack))
            LinkSend(&back, now, ack, sizeof ack);
        while (LinkTake(&back, now, &parcel)) {
            (void)Com_SnapSenderReadAck(&sender, parcel.bytes, parcel.size);
            free(parcel.bytes);
        }
    }
    printf("prediction: %llu corrections, %llu ticks replayed, client differed from the server on %llu of %d ticks, "
           "delta bytes %llu, whole bytes %llu\n",
           (unsigned long long)corrections, (unsigned long long)replayed, (unsigned long long)differed, TICKS,
           (unsigned long long)delta_bytes, (unsigned long long)whole_bytes);
    Test_Check(corrections > TICKS / 8, "snapshots corrected the client many times");
    Test_Check(differed > 0, "the guesses were wrong sometimes, so the corrections mattered");
    Test_Check(sender.sent.count <= KEEP && receiver.held.count <= KEEP, "memory stays inside keep");
    LinkFree(&forward);
    LinkFree(&back);
    Com_SnapSenderClose(&sender);
    Com_SnapReceiverClose(&receiver);
    Com_RollbackClose(&rb);
    Com_SimClose(&client);
    Com_SimClose(&server);
}

int main(void) {
    TestDeltaIsSmall();
    TestSizeChanges();
    TestRefusals();
    TestKeepBoundsMemory();
    TestLossyExchange();
    TestPrediction();
    return 0;
}
