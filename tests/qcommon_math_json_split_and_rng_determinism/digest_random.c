/* SPDX-License-Identifier: GPL-3.0-or-later */
/* com_rng.c, com_badge_seed.c and com_award.c. The award store is the only fake. */
#include <stdio.h>

#include "../test_text.h"
#include "motech/status.h"
#include "qcommon/com_award.h"
#include "qcommon/com_badge_seed.h"
#include "qcommon/com_rng.h"
#include "suite.h"

enum { STREAM_KEYED, STREAM_AUTHORITY, STREAM_EVENT, STREAM_LOCAL };
enum { STREAMS = STREAM_LOCAL + (int)COM_RNG_MODULE_COUNT };

static constexpr unsigned all_streams = (1U << (unsigned)STREAMS) - 1U;

typedef struct {
    uint64_t stream[STREAMS];
} Streams;

static bool drawn_by(unsigned mask, int stream) {
    return (mask >> (unsigned)stream & 1U) != 0;
}

/* One second of fixed ticks from a seed, drawing only the streams of the mask. */
static Streams second_of_draws(uint64_t seed, uint32_t hertz, unsigned mask) {
    Digest digests[STREAMS];
    for (int s = 0; s < STREAMS; ++s)
        digests[s] = Digest_Start();
    Com_RngReseed(seed);
    for (uint32_t tick = 0; tick < hertz; ++tick) {
        Com_RngSharedAdvance();
        if (drawn_by(mask, STREAM_KEYED)) {
            MoTechRng keyed = Com_RngSharedKeyed(Com_RngSharedStep(), tick % 5, 984);
            Digest_U64(&digests[STREAM_KEYED], motech_rng_next_u32(&keyed));
        }
        if (drawn_by(mask, STREAM_AUTHORITY))
            Digest_U64(&digests[STREAM_AUTHORITY], motech_rng_next_u32(Com_RngSharedAuthority()));
        if (drawn_by(mask, STREAM_EVENT))
            Digest_U64(&digests[STREAM_EVENT], Com_RngSharedEvent());
        for (int m = 0; m < (int)COM_RNG_MODULE_COUNT; ++m)
            if (drawn_by(mask, STREAM_LOCAL + m))
                Digest_U64(&digests[STREAM_LOCAL + m],
                           motech_rng_next_u32(Com_RngLocal((Com_RngModule)m)));
    }
    Test_Check(Com_RngSharedStep() == hertz, "one second of ticks is one step a tick");
    Streams out;
    for (int s = 0; s < STREAMS; ++s)
        out.stream[s] = digests[s].value;
    return out;
}

static void snapshot_repeats(Digest *digest) {
    uint8_t saved[COM_RNG_SNAPSHOT_BYTES];
    Suite_Fill(saved, sizeof saved);
    Test_Check(Com_RngSharedWrite(saved) == MOTECH_OK, "a snapshot is written");
    Digest_Bytes(digest, saved, sizeof saved);
    const uint32_t event = Com_RngSharedEvent();
    const uint32_t authority = motech_rng_next_u32(Com_RngSharedAuthority());
    MoTechRng *local = Com_RngLocal(COM_RNG_NOISE);
    const uint32_t drawn = motech_rng_next_u32(local);
    const MoTechRng after = *local;
    Com_RngSharedAdvance();
    Test_Check(Com_RngSharedRead(saved, sizeof saved) == MOTECH_OK, "the snapshot is read back");
    Test_Check(Com_RngSharedEvent() == event &&
                   motech_rng_next_u32(Com_RngSharedAuthority()) == authority,
               "the Shared draws repeat");
    Test_Check(Com_RngLocal(COM_RNG_NOISE)->state == after.state,
               "a snapshot does not move a Local generator");
    Digest_U64(digest, drawn);
}

uint64_t Scenario_Random(int variant) {
    static const uint32_t hertz[RANDOM_VARIANTS] = {37, 60, 144, 984};
    static const uint64_t seeds[] = {0, 1, UINT64_C(0x8000000000000000), UINT64_MAX};
    Digest digest = Digest_Start();
    for (size_t i = 0; i < sizeof seeds / sizeof seeds[0]; ++i) {
        const Streams all = second_of_draws(seeds[i], hertz[variant], all_streams);
        /* Leave another state behind: a reseed forgets all of it. */
        (void)second_of_draws(~seeds[i], 7, all_streams);
        const Streams again = second_of_draws(seeds[i], hertz[variant], all_streams);
        Test_Check(memcmp(&all, &again, sizeof all) == 0, "a reseed restarts every stream");
        for (int s = 0; s < STREAMS; ++s) {
            const Streams alone = second_of_draws(seeds[i], hertz[variant], 1U << (unsigned)s);
            Test_Check(alone.stream[s] == all.stream[s], "a stream does not move another");
            for (int other = 0; other < s; ++other)
                Test_Check(all.stream[s] != all.stream[other], "streams draw their own numbers");
            Digest_U64(&digest, all.stream[s]);
        }
        const Streams next = second_of_draws(seeds[i] ^ 1U, hertz[variant], all_streams);
        for (int s = 0; s < STREAMS; ++s)
            Test_Check((next.stream[s] == all.stream[s]) == (s == STREAM_EVENT),
                       "a seed changes every stream but the event generator");
        snapshot_repeats(&digest);
    }
    return digest.value;
}

/* The bits of the profile record a seed owns. */
static void written_bits(uint8_t *mask) {
    static const struct {
        int at, bits;
    } fields[] = {
        {COM_PROFILE_PLAYS, COM_SEED_BADGES * 8},
        {COM_PROFILE_AWARDS, COM_SEED_BADGES + COM_SEED_MEDALS},
        {COM_PROFILE_CHARACTERS, COM_SEED_CHARACTERS},
        {COM_PROFILE_TRIALS, COM_SEED_BADGES},
        {COM_PROFILE_TOTALS, COM_SEED_TOTALS * 32},
        {COM_PROFILE_UNLOCKS, COM_SEED_UNLOCKS},
    };
    memset(mask, 0, COM_PROFILE_BYTES);
    for (size_t f = 0; f < sizeof fields / sizeof fields[0]; ++f)
        for (int bit = 0; bit < fields[f].bits; ++bit) {
            uint8_t *byte = &mask[fields[f].at + bit / 8];
            *byte = (uint8_t)((unsigned)*byte | 1U << (unsigned)(bit % 8));
        }
}

static bool bit_of(const uint8_t *bytes, int bit) {
    return ((unsigned)bytes[bit / 8] >> (unsigned)(bit % 8) & 1U) != 0;
}

static void badge_record(Digest *digest, int slot, uint32_t seed) {
    uint8_t record[COM_PROFILE_BYTES], again[COM_PROFILE_BYTES], mask[COM_PROFILE_BYTES];
    Suite_Fill(record, sizeof record);
    written_bits(mask);
    Com_BadgeSeedApply(record, slot, seed);
    memcpy(again, record, sizeof again);
    Com_BadgeSeedApply(again, slot, seed);
    Test_Check(memcmp(record, again, sizeof record) == 0, "a second apply changes nothing");
    for (int i = 0; i < COM_PROFILE_BYTES; ++i) {
        const unsigned owned = mask[i], others = owned ^ 0xFFU;
        Test_Check(((unsigned)record[i] & others) == ((unsigned)Suite_Poison & others),
                   "the other fields stay as they are");
        record[i] = (uint8_t)((unsigned)record[i] & owned);
    }
    for (int i = 0; i < COM_SEED_BADGES; ++i)
        Test_Check(bit_of(record + COM_PROFILE_AWARDS, i) == (record[COM_PROFILE_PLAYS + i] >= 2),
                   "match counts agree with the badges");
    Test_Check(bit_of(record + COM_PROFILE_AWARDS, slot % COM_SEED_BADGES),
               "a slot holds its own badge");
    Test_Check(((unsigned)record[COM_PROFILE_CHARACTERS] & 0xA1U) == 0xA1U &&
                   ((unsigned)record[COM_PROFILE_UNLOCKS] & 0x1DU) == 0x1DU,
               "what a new profile has stays unlocked");
    for (size_t i = 0; i < COM_SEED_TOTALS; ++i) {
        int32_t total;
        memcpy(&total, &record[COM_PROFILE_TOTALS + i * sizeof total], sizeof total);
        Test_Check(total >= 1 && total <= 999, "a total from 1 to 999");
    }
    Digest_Bytes(digest, record, sizeof record);
}

uint64_t Scenario_Badges(int variant) {
    static const uint32_t seeds[BADGE_VARIANTS] = {1, 2, 984, UINT32_MAX};
    Digest digest = Digest_Start();
    uint64_t by_slot[4];
    for (int slot = 0; slot < 4; ++slot) {
        Digest one = Digest_Start();
        badge_record(&one, slot, seeds[variant]);
        by_slot[slot] = one.value;
        for (int other = 0; other < slot; ++other)
            Test_Check(by_slot[other] != one.value, "each slot draws its own values");
        Digest_U64(&digest, one.value);
    }
    badge_record(&digest, COM_SEED_BADGES + 1, seeds[variant]);
    return digest.value;
}

typedef struct {
    uint64_t held[COM_PROFILES][COM_AWARD_BANKS];
    bool in_use[COM_PROFILES];
    Digest *log;
} Store;

static bool store_present(void *context, int profile) {
    const Store *store = context;
    return store->in_use[profile];
}

static bool store_get(void *context, int profile, Com_AwardBank bank, int index) {
    const Store *store = context;
    return (store->held[profile][bank] >> (unsigned)index & 1U) != 0;
}

static void store_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    Store *store = context;
    Test_Check(store->in_use[profile] && index >= 0 && index < Com_AwardBankCount(bank),
               "only an award of a profile in use is written");
    const uint64_t bit = UINT64_C(1) << (unsigned)index;
    store->held[profile][bank] =
        on ? store->held[profile][bank] | bit : store->held[profile][bank] & ~bit;
}

static void heard(void *user, const char *text) {
    Store *store = user;
    Digest_Bytes(store->log, text, strlen(text) + 1);
}

static void run_commands(MoTechConsole *console, int variant) {
    char grant[32];
    Test_Text(grant, sizeof grant, "badge grant %d 0", variant);
    const char *const lines[] = {
        "badge none",
        grant,
        "badge list",
        "medal mask 0xFFFF 2",
        "medal revoke 13 2",
        "icon all",
        "icon revoke all 0",
        "unlock mask ffffffffffffffff",
        "unlock grant 32",
        "unlock grant -1",
        "badge mask 00000000000000001",
        "badge mask 0x",
        "badge mask g",
        "badge grant",
        "badge list 1",
        "badge list 4",
        "badge list 0 extra",
        "badge steal",
        "medal",
    };
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i)
        Test_Check(motech_console_exec(console, lines[i]) == MOTECH_OK, "a command runs");
}

uint64_t Scenario_Awards(int variant) {
    static const char *const names[COM_AWARD_BANKS] = {"badge", "medal", "icon", "unlock"};
    static const int counts[COM_AWARD_BANKS] = {36, 14, 36, 32};
    Digest digest = Digest_Start();
    Store store;
    Suite_Fill(&store, sizeof store);
    store.log = &digest;
    /* The profiles start with no award: that is the input, not fresh memory. */
    memset(store.held, 0, sizeof store.held);
    for (int p = 0; p < COM_PROFILES; ++p)
        store.in_use[p] = p != 1;
    for (int bank = 0; bank < COM_AWARD_BANKS; ++bank) {
        const Com_AwardBank b = (Com_AwardBank)bank;
        Test_Check(strcmp(Com_AwardBankName(b), names[bank]) == 0 &&
                       Com_AwardBankCount(b) == counts[bank],
                   "a bank by name and size");
    }
    Test_Check(!Com_AwardBankName(COM_AWARD_BANKS) && !Com_AwardBankName((Com_AwardBank)-1) &&
                   Com_AwardBankCount(COM_AWARD_BANKS) == 0 &&
                   Com_AwardBankCount((Com_AwardBank)-1) == 0,
               "no bank outside the table");

    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(cvars && console, "a console");
    motech_console_set_output(console, heard, &store);

    const Com_AwardStore calls = {store_present, store_get, store_set};
    Com_AwardConsole award, second;
    Suite_Fill(&award, sizeof award);
    Suite_Fill(&second, sizeof second);
    Test_Check(Com_AwardConsoleInit(&award, console, &calls, &store), "the commands register");
    Test_Check(!Com_AwardConsoleInit(&second, console, &calls, &store), "taken names are refused");
    run_commands(console, variant);

    for (int p = 0; p < COM_PROFILES; ++p)
        for (int bank = 0; bank < COM_AWARD_BANKS; ++bank) {
            const Com_AwardBank b = (Com_AwardBank)bank;
            const uint64_t mask = Com_AwardMask(&award, p, b);
            Test_Check(mask >> (unsigned)counts[bank] == 0, "a mask holds the awards of its bank");
            Digest_U64(&digest, mask);
        }
    Test_Check(Com_AwardSetMask(&award, 3, COM_AWARD_MEDAL, UINT64_MAX) &&
                   Com_AwardMask(&award, 3, COM_AWARD_MEDAL) == 0x3FFF &&
                   !Com_AwardSetMask(&award, 1, COM_AWARD_MEDAL, 1) &&
                   !Com_AwardSetMask(&award, -1, COM_AWARD_MEDAL, 1) &&
                   !Com_AwardSetMask(&award, COM_PROFILES, COM_AWARD_MEDAL, 1) &&
                   !Com_AwardSetMask(&award, 0, COM_AWARD_BANKS, 1) &&
                   Com_AwardMask(&award, COM_PROFILES, COM_AWARD_MEDAL) == 0 &&
                   Com_AwardMask(NULL, 0, COM_AWARD_MEDAL) == 0,
               "bits past a bank drop and absent profiles refuse");

    Com_AwardConsoleShutdown(&award);
    Com_AwardConsoleShutdown(&award);
    for (int bank = 0; bank < COM_AWARD_BANKS; ++bank)
        Test_Check(!motech_console_has_command(console, names[bank]), "the commands are removed");
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    return digest.value;
}
