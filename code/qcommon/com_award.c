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
    return count >= 64 ? ~(uint64_t)0 : ((uint64_t)1 << count) - 1;
}

uint64_t Com_AwardMask(const Com_AwardConsole *console, int profile, Com_AwardBank bank) {
    uint64_t mask = 0;
    if (!console || !console->store.get || bank < 0 || bank >= COM_AWARD_BANKS || profile < 0 || profile >= COM_PROFILES)
        return 0;
    for (int i = 0; i < banks[bank].count; ++i)
        if (console->store.get(console->context, profile, bank, i))
            mask |= (uint64_t)1 << i;
    return mask;
}

bool Com_AwardSetMask(const Com_AwardConsole *console, int profile, Com_AwardBank bank, uint64_t mask) {
    if (!console || !console->store.set || !console->store.present || bank < 0 || bank >= COM_AWARD_BANKS ||
        profile < 0 || profile >= COM_PROFILES || !console->store.present(console->context, profile))
        return false;
    for (int i = 0; i < banks[bank].count; ++i)
        console->store.set(console->context, profile, bank, i, (mask >> i & 1) != 0);
    return true;
}

#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
static void say(Com_AwardConsole *console, const char *format, ...) {
    char line[COM_COMMAND_TEXT];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    Com_Print(console->common, line);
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
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
        text += 2;
    for (; text[digits]; ++digits) {
        const char c = text[digits];
        const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                        : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0 || digits >= 16)
            return false;
        value = value << 4 | (uint64_t)digit;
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
            mask |= (uint64_t)1 << index;
        else
            mask &= ~((uint64_t)1 << index);
        (void)Com_AwardSetMask(console, p, bank, mask);
        report(console, bank, p);
    }
    if (!any)
        say(console, "%s: no profile is in use", banks[bank].name);
    return any;
}

static void award_command(void *context, const Com_Command *command) {
    const Com_AwardSlot *slot = context;
    Com_AwardConsole *console = slot->console;
    const Com_AwardBank bank = slot->bank;
    const char *verb = command->argc > 1 ? command->argv[1] : "list";
    const char *name = banks[bank].name;
    const char *profile_text = NULL;
    uint64_t arg = 0;
    int index = -1, code, first, last;
    size_t used = 2;

    if (!strcmp(verb, "list")) {
        code = 'l';
    } else if (!strcmp(verb, "grant") || !strcmp(verb, "revoke")) {
        code = verb[0] == 'g' ? 'g' : 'r';
        if (command->argc < 3 || !parse_award(console, bank, command->argv[2], &index)) {
            if (command->argc < 3)
                say(console, "usage: %s %s <0-%d|all> [profile]", name, verb, banks[bank].count - 1);
            return;
        }
        used = 3;
    } else if (!strcmp(verb, "mask")) {
        code = 'm';
        if (command->argc < 3 || !parse_mask(command->argv[2], &arg)) {
            say(console, "usage: %s mask <hex> [profile]", name);
            return;
        }
        used = 3;
    } else if (!strcmp(verb, "all") || !strcmp(verb, "none")) {
        code = 'm';
        arg = verb[0] == 'a' ? full_mask(bank) : 0;
    } else {
        say(console, "usage: %s <list|grant|revoke|mask|all|none> ...", name);
        return;
    }
    if (command->argc > used + 1) {
        say(console, "%s: too many arguments", name);
        return;
    }
    if (command->argc > used)
        profile_text = command->argv[used];
    if (!parse_profiles(console, profile_text, &first, &last))
        return;
    (void)for_profiles(console, bank, first, last, profile_text && strcmp(profile_text, "all"), arg, index, code);
}

static const char *const award_help[COM_AWARD_BANKS] = {
    [COM_AWARD_BADGE] = "badge <list|grant|revoke|mask|all|none> [n|hex] [profile] : player badges, bits 0-35",
    [COM_AWARD_MEDAL] = "medal <list|grant|revoke|mask|all|none> [n|hex] [profile] : match medals, bits 0-13",
    [COM_AWARD_ICON] = "icon <list|grant|revoke|mask|all|none> [n|hex] [profile] : character kind icons, bits 0-35",
    [COM_AWARD_UNLOCK] = "unlock <list|grant|revoke|mask|all|none> [n|hex] [profile] : profile unlocks, bits 0-31",
};

bool Com_AwardConsoleInit(Com_AwardConsole *console, Com_Context *common, const Com_AwardStore *store, void *context) {
    if (!console || !common || !store || !store->present || !store->get || !store->set)
        return false;
    *console = (Com_AwardConsole){.common = common, .store = *store, .context = context};
    for (int i = 0; i < COM_AWARD_BANKS; ++i) {
        console->slots[i] = (Com_AwardSlot){.console = console, .bank = (Com_AwardBank)i};
        if (Com_CommandFind(&common->commands, banks[i].name))
            return false;
    }
    for (int i = 0; i < COM_AWARD_BANKS; ++i)
        if (!Com_CommandRegisterHelp(&common->commands, banks[i].name, award_help[i], award_command,
                                     &console->slots[i])) {
            while (i--)
                (void)Com_CommandUnregister(&common->commands, banks[i].name);
            return false;
        }
    return true;
}

void Com_AwardConsoleShutdown(Com_AwardConsole *console) {
    if (!console || !console->common)
        return;
    for (int i = 0; i < COM_AWARD_BANKS; ++i) {
        const Com_CommandEntry *entry = Com_CommandFind(&console->common->commands, banks[i].name);
        if (entry && entry->context == &console->slots[i])
            (void)Com_CommandUnregister(&console->common->commands, banks[i].name);
    }
}
