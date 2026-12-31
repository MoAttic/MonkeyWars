/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_award.h"
#include "com_matchspec.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const struct {
    const char *name;
    int count;
    const char *what;
} banks[COM_AWARD_BANKS] = {
    [COM_AWARD_BADGE] = {"badge", 36, "character badge"},
    [COM_AWARD_MEDAL] = {"medal", 14, "match medal"},
    [COM_AWARD_ICON] = {"icon", 36, "character kind icon"},
    [COM_AWARD_UNLOCK] = {"unlock", 32, "profile unlock"},
};

const char *Com_AwardBankName(Com_AwardBank bank) {
    return bank >= 0 && bank < COM_AWARD_BANKS ? banks[bank].name : NULL;
}
int Com_AwardBankCount(Com_AwardBank bank) {
    return bank >= 0 && bank < COM_AWARD_BANKS ? banks[bank].count : 0;
}

static uint64_t full_mask(Com_AwardBank bank) {
    const int count = banks[bank].count;
    return count >= 64 ? ~(uint64_t)0 : ((uint64_t)1 << (unsigned)count) - 1;
}

/* Whether the bank and the profile number both exist. */
static bool known(Com_AwardBank bank, int profile) {
    const bool banked = bank >= 0 && bank < COM_AWARD_BANKS;
    return banked && profile >= 0 && profile < COM_PROFILES;
}

uint64_t Com_AwardMask(const Com_AwardConsole *console, int profile, Com_AwardBank bank) {
    uint64_t mask = 0;
    if (!console || !console->store.get || !known(bank, profile))
        return 0;
    for (int i = 0; i < banks[bank].count; ++i)
        if (console->store.get(console->context, profile, bank, i))
            mask |= (uint64_t)1 << (unsigned)i;
    return mask;
}

bool Com_AwardSetMask(const Com_AwardConsole *console, int profile, Com_AwardBank bank, uint64_t mask) {
    const bool writes = console && console->store.set && console->store.present;
    if (!writes || !known(bank, profile) || !console->store.present(console->context, profile))
        return false;
    for (int i = 0; i < banks[bank].count; ++i)
        console->store.set(console->context, profile, bank, i, (mask >> (unsigned)i & 1U) != 0);
    return true;
}

[[gnu::format(printf, 2, 3)]] static void say(Com_AwardConsole *console, const char *format, ...);

/**
 * Prints one formatted line on the console.
 *
 * @param console The award console.
 * @param format printf format.
 */
static void say(Com_AwardConsole *console, const char *format, ...) {
    char line[COM_AWARD_LINE];
    va_list args;
    va_start(args, format);
    if (vsnprintf(line, sizeof line, format, args) < 0)
        line[0] = '\0';
    va_end(args);
    motech_console_print(console->console, line);
}

static int popcount64(uint64_t value) {
    int count = 0;
    for (; value; value &= value - 1)
        ++count;
    return count;
}

/* A mask in hex, with or without 0x, 1 to 16 digits. */
static bool parse_mask(const char *text, uint64_t *out) {
    uint64_t value = 0;
    size_t digits = 0;
    if (text[0] == '0') {
        if (text[1] == 'x' || text[1] == 'X')
            text += 2;
    }
    for (; text[digits]; ++digits) {
        const char c = text[digits];
        int digit;
        if (c >= '0' && c <= '9')
            digit = c - '0';
        else if (c >= 'a' && c <= 'f')
            digit = c - 'a' + 10;
        else
            digit = c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0 || digits >= 16)
            return false;
        value = value << 4U | (uint64_t)digit;
    }
    if (!digits)
        return false;
    *out = value;
    return true;
}

/* The profiles a command names: first and last, both inclusive. Text of "all" or none given is every profile. */
static bool parse_profiles(Com_AwardConsole *console, const char *text, int *first, int *last) {
    int one;
    if (!text || !strcmp(text, "all")) {
        *first = 0;
        *last = COM_PROFILES - 1;
        return true;
    }
    if (!Com_MatchParseInt(text, 0, COM_PROFILES - 1, &one)) {
        say(console, "no such profile \"%s\", use 0-%d or all", text, COM_PROFILES - 1);
        return false;
    }
    *first = *last = one;
    return true;
}

/* An award number 0 to count - 1, or "all" (index -1). */
static bool parse_award(Com_AwardConsole *console, Com_AwardBank bank, const char *text, int *index) {
    if (!strcmp(text, "all")) {
        *index = -1;
        return true;
    }
    if (!Com_MatchParseInt(text, 0, banks[bank].count - 1, index)) {
        say(console, "%s: no such %s \"%s\", use 0-%d or all", banks[bank].name, banks[bank].what, text,
            banks[bank].count - 1);
        return false;
    }
    return true;
}

static void report(Com_AwardConsole *console, Com_AwardBank bank, int profile) {
    const uint64_t mask = Com_AwardMask(console, profile, bank);
    say(console, "%s profile %d: 0x%llx (%d of %d)", banks[bank].name, profile, (unsigned long long)mask,
        popcount64(mask), banks[bank].count);
}

/* Runs act on every present profile of the range. An explicit absent profile is refused, "all" skips absent ones. */
static bool for_profiles(Com_AwardConsole *console, Com_AwardBank bank, int first, int last, bool named,
                         uint64_t arg, int index, int verb) {
    bool any = false;
    for (int p = first; p <= last; ++p) {
        if (!console->store.present(console->context, p)) {
            if (named) {
                say(console, "%s: profile %d is not in use", banks[bank].name, p);
                return false;
            }
            continue;
        }
        any = true;
        if (verb == 'l') {
            report(console, bank, p);
            continue;
        }
        uint64_t mask = Com_AwardMask(console, p, bank);
        if (verb == 'm')
            mask = arg & full_mask(bank);
        else if (index < 0)
            mask = verb == 'g' ? full_mask(bank) : 0;
        else if (verb == 'g')
            mask |= (uint64_t)1 << (unsigned)index;
        else
            mask &= ~((uint64_t)1 << (unsigned)index);
        (void)Com_AwardSetMask(console, p, bank, mask);
        report(console, bank, p);
    }
    if (!any)
        say(console, "%s: no profile is in use", banks[bank].name);
    return any;
}

/** What one award command asks for. */
typedef struct Request {
    uint64_t arg;
    int code;  /* 'l' list, 'g' grant, 'r' revoke, 'm' set the mask */
    int index; /* the award of a grant or revoke, -1 for all */
    int used;  /* the words the verb takes, the command name included */
} Request;

/* Reads the verb and its operand. False after the usage or the fault was printed. */
static bool parse_verb(Com_AwardConsole *console, Com_AwardBank bank, int argc, const char *const *argv,
                       Request *request) {
    const char *verb = argc > 1 ? argv[1] : "list";
    const char *name = banks[bank].name;
    if (!strcmp(verb, "list")) {
        request->code = 'l';
    } else if (!strcmp(verb, "grant") || !strcmp(verb, "revoke")) {
        request->code = verb[0] == 'g' ? 'g' : 'r';
        if (argc < 3 || !parse_award(console, bank, argv[2], &request->index)) {
            if (argc < 3)
                say(console, "usage: %s %s <0-%d|all> [profile]", name, verb, banks[bank].count - 1);
            return false;
        }
        request->used = 3;
    } else if (!strcmp(verb, "mask")) {
        request->code = 'm';
        if (argc < 3 || !parse_mask(argv[2], &request->arg)) {
            say(console, "usage: %s mask <hex> [profile]", name);
            return false;
        }
        request->used = 3;
    } else if (!strcmp(verb, "all") || !strcmp(verb, "none")) {
        request->code = 'm';
        request->arg = verb[0] == 'a' ? full_mask(bank) : 0;
    } else {
        say(console, "usage: %s <list|grant|revoke|mask|all|none> ...", name);
        return false;
    }
    return true;
}

/**
 * One award command: badge, medal, icon or unlock, by the bank its slot names.
 *
 * @param console The console that ran it, unused: the slot holds the award console.
 * @param context The Com_AwardSlot of the bank.
 * @param argc Argument count with the command name.
 * @param argv Arguments with the command name first.
 */
static void award_command(MoTechConsole *console_unused, void *context, int argc, const char *const *argv) {
    (void)console_unused;
    const Com_AwardSlot *slot = context;
    Com_AwardConsole *console = slot->console;
    const Com_AwardBank bank = slot->bank;
    const char *profile_text = NULL;
    Request request = {.index = -1, .used = 2};
    int first, last;

    if (!parse_verb(console, bank, argc, argv, &request))
        return;
    if (argc > request.used + 1) {
        say(console, "%s: too many arguments", banks[bank].name);
        return;
    }
    if (argc > request.used)
        profile_text = argv[request.used];
    if (!parse_profiles(console, profile_text, &first, &last))
        return;
    (void)for_profiles(console, bank, first, last, profile_text && strcmp(profile_text, "all") != 0, request.arg,
                       request.index, request.code);
}

static const char *const award_help[COM_AWARD_BANKS] = {
    [COM_AWARD_BADGE] = "badge <list|grant|revoke|mask|all|none> [n|hex] [profile] : player badges, bits 0-35",
    [COM_AWARD_MEDAL] = "medal <list|grant|revoke|mask|all|none> [n|hex] [profile] : match medals, bits 0-13",
    [COM_AWARD_ICON] = "icon <list|grant|revoke|mask|all|none> [n|hex] [profile] : character kind icons, bits 0-35",
    [COM_AWARD_UNLOCK] = "unlock <list|grant|revoke|mask|all|none> [n|hex] [profile] : profile unlocks, bits 0-31",
};

/**
 * Registers badge, medal, icon and unlock through motech_console_register.
 *
 * @param award Award console state, kept alive by the caller.
 * @param console Console that takes the commands.
 * @param store The game's award store.
 * @param context Passed to every store call.
 * @return True when all four registered, false with none registered otherwise.
 */
bool Com_AwardConsoleInit(Com_AwardConsole *award, MoTechConsole *console, const Com_AwardStore *store, void *context) {
    const bool given = award && console && store;
    if (!given)
        return false;
    if (!store->present || !store->get || !store->set)
        return false;
    *award = (Com_AwardConsole){.console = console, .store = *store, .context = context};
    for (int i = 0; i < COM_AWARD_BANKS; ++i) {
        award->slots[i] = (Com_AwardSlot){.console = award, .bank = (Com_AwardBank)i};
        if (motech_console_has_command(console, banks[i].name))
            return false;
    }
    for (int i = 0; i < COM_AWARD_BANKS; ++i)
        if (motech_console_register(console, banks[i].name, award_command, &award->slots[i], award_help[i]) != MOTECH_OK) {
            while (i--)
                (void)motech_console_unregister(console, banks[i].name);
            return false;
        }
    return true;
}

/**
 * Removes the award commands from the console.
 *
 * @param award Award console state that registered them.
 */
void Com_AwardConsoleShutdown(Com_AwardConsole *award) {
    if (!award || !award->console)
        return;
    for (int i = 0; i < COM_AWARD_BANKS; ++i)
        (void)motech_console_unregister(award->console, banks[i].name);
    award->console = nullptr;
}
