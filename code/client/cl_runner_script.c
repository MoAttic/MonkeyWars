/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cl_runner_script.h"
#include "qcommon/com_format.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const struct {
    const char *name;
    uint16_t bit;
} button_names[] = {
    {"A", RUNNER_A},   {"B", RUNNER_B},   {"Z", RUNNER_Z},   {"START", RUNNER_START}, {"DU", RUNNER_DU},
    {"DD", RUNNER_DD}, {"DL", RUNNER_DL}, {"DR", RUNNER_DR}, {"L", RUNNER_L},         {"R", RUNNER_R},
    {"CU", RUNNER_CU}, {"CD", RUNNER_CD}, {"CL", RUNNER_CL}, {"CR", RUNNER_CR},
};

static int parse_buttons(const char *text, size_t length, uint16_t *buttons)
{
    *buttons = 0;
    while (length) {
        size_t n = 0;
        while (n < length && text[n] != '+') ++n;
        int found = 0;
        for (size_t i = 0; i < sizeof button_names / sizeof button_names[0]; ++i)
            if (strlen(button_names[i].name) == n && !strncmp(button_names[i].name, text, n)) {
                *buttons |= button_names[i].bit;
                found = 1;
            }
        if (!found) return 0;
        text += n;
        length -= n;
        if (length) {
            ++text, --length;
            if (!length) return 0; /* a '+' with no button after it */
        }
    }
    return *buttons != 0;
}

/* A whole decimal number in lo..hi that ends at stop, which *at moves past. No blank and no plus sign. */
static int take_number(const char **at, char stop, long lo, long hi, long *out)
{
    const char *from = *at;
    if (*from != '-' && !isdigit((unsigned char)*from)) return 0;
    char *end = NULL;
    errno = 0;
    const long value = strtol(from, &end, 10);
    const bool unread = end == from || errno == ERANGE;
    if (unread || *end != stop) return 0;
    if (value < lo || value > hi) return 0;
    *out = value;
    *at = stop ? end + 1 : end;
    return 1;
}

/* A step of every pad, and the largest mask of a press. */
enum { EVERY_PAD = (int)((1U << (unsigned)RUNNER_PADS) - 1U) };
static_assert(EVERY_PAD <= UINT8_MAX, "a step names its pads in one byte");

/* The pad mask after the '@' of a press: hexadecimal 1 to EVERY_PAD. */
static int parse_mask(const char *text, unsigned *mask)
{
    if (!isxdigit((unsigned char)*text)) return 0;
    char *end = NULL;
    const unsigned long value = strtoul(text, &end, 16);
    if (*end || !value || value > EVERY_PAD) return 0;
    *mask = (unsigned)value;
    return 1;
}

/* The steps that are one word. */
static const struct {
    const char *word;
    RunnerStepKind kind;
    int32_t arg, polls;
} plain_steps[] = {
    {"start", RUNNER_STEP_START, 0, 0},
    {"cheats", RUNNER_STEP_CHEATS, 0, 0},
    {"timeup", RUNNER_STEP_END_ROUND, RUNNER_END_TIME_UP, 0},
    {"win", RUNNER_STEP_END_ROUND, RUNNER_END_WIN, 0},
    {"seated", RUNNER_STEP_SEATED, 0, 6000},
    {"mark", RUNNER_STEP_SCREEN_MARK, 0, 0},
    {"same", RUNNER_STEP_SCREEN_SAME, 0, 240},
};

/* The steps that take one number from least to most. A waiting step takes it as what it waits for. A timed one runs for so
 * many polls and has a fixed argument. */
static const struct {
    const char *word;
    long least, most;
    RunnerStepKind kind;
    int32_t given; /* the polls of a waiting step, the argument of a timed one */
    bool timed;
    uint8_t pads;
} number_steps[] = {
    {"owner", INT32_MIN, INT32_MAX, RUNNER_STEP_OWNER, 2400, false, 1},
    {"match", 0, 1, RUNNER_STEP_MATCH, 6000, false, 1},
    {"level", 0, RUNNER_LEVELS - 1, RUNNER_STEP_LEVEL, 6000, false, 1},
    {"boss", RUNNER_BOSS_KIND_FIRST, RUNNER_BOSS_KIND_FIRST + RUNNER_BOSS_KINDS - 1, RUNNER_STEP_BOSS, 6000, false, 1},
    {"bots", 0, RUNNER_SLOTS, RUNNER_STEP_BOTS, 0, false, 1},
    {"chickens", 0, CHICKENS_MAX, RUNNER_STEP_CHICKENS, RUNNER_CHICKENS_POLLS, false, 1},
    {"shot", 0, 999999, RUNNER_STEP_SHOT, 240, false, 1},
    {"idle", 1, INT32_MAX, RUNNER_STEP_IDLE, 0, true, 1},
    {"combat", 1, INT32_MAX, RUNNER_STEP_COMBAT, 0, true, EVERY_PAD},
    {"measure", 1, INT32_MAX, RUNNER_STEP_MEASURE, 1, true, EVERY_PAD},
    {"flick", 1, INT32_MAX, RUNNER_STEP_MEASURE, RUNNER_MEASURE_FLICK, true, 1},
    {"show", 1, INT32_MAX, RUNNER_STEP_MEASURE, RUNNER_MEASURE_SHOW, true, 1},
};

static int parse_plain(const char *key, RunnerStep *step)
{
    for (size_t i = 0; i < sizeof plain_steps / sizeof plain_steps[0]; ++i) {
        if (strcmp(key, plain_steps[i].word) != 0) continue;
        step->kind = (uint8_t)plain_steps[i].kind;
        step->arg = plain_steps[i].arg;
        step->polls = plain_steps[i].polls;
        return 1;
    }
    return 0;
}

static int parse_press(const char *value, RunnerStep *step)
{
    const char *at = strchr(value, '@');
    unsigned mask = 1;
    if (at && !parse_mask(at + 1, &mask)) return 0;
    if (!parse_buttons(value, at ? (size_t)(at - value) : strlen(value), &step->buttons)) return 0;
    step->kind = RUNNER_STEP_PRESS, step->pads = (uint8_t)mask, step->polls = 12, step->arg = 4;
    return 1;
}

static int parse_stick(const char *value, RunnerStep *step)
{
    long x = 0, y = 0, polls = 0;
    if (!take_number(&value, ',', -128, 127, &x) || !take_number(&value, ':', -128, 127, &y) ||
        !take_number(&value, 0, 1, INT32_MAX, &polls))
        return 0;
    step->kind = RUNNER_STEP_STICK;
    step->arg = (int32_t)((((uint32_t)x & 0xFFU) << 8U) | ((uint32_t)y & 0xFFU));
    step->polls = (int32_t)polls;
    return 1;
}

static int parse_number_step(const char *key, const char *value, RunnerStep *step)
{
    for (size_t i = 0; i < sizeof number_steps / sizeof number_steps[0]; ++i) {
        if (strcmp(key, number_steps[i].word) != 0) continue;
        long number = 0;
        if (!take_number(&value, 0, number_steps[i].least, number_steps[i].most, &number)) return 0;
        const bool timed = number_steps[i].timed;
        step->kind = (uint8_t)number_steps[i].kind;
        step->pads = number_steps[i].pads;
        step->arg = timed ? number_steps[i].given : (int32_t)number;
        step->polls = timed ? (int32_t)number : number_steps[i].given;
        return 1;
    }
    return 0;
}

static int parse_step(const char *word, RunnerStep *step)
{
    char key[16];
    const char *value = strchr(word, '=');
    size_t length = value ? (size_t)(value - word) : strlen(word);
    if (length >= sizeof key) return 0;
    memcpy(key, word, length);
    key[length] = 0;
    memset(step, 0, sizeof *step);
    step->pads = 1;
    step->note = "scripted step";
    if (!value) return parse_plain(key, step);
    ++value;
    if (!strcmp(key, "press")) return parse_press(value, step);
    if (!strcmp(key, "stick")) return parse_stick(value, step);
    return parse_number_step(key, value, step);
}

static int is_blank(char c) { return c == ' ' || c == '\t' || c == '\n'; }

/* Copies the word text begins with and answers its length. A word too long for the room is not copied. */
static size_t copy_word(const char *text, char *word, size_t room)
{
    size_t n = 0;
    while (text[n] && !is_blank(text[n])) ++n;
    if (n >= room) return n;
    memcpy(word, text, n);
    word[n] = 0;
    return n;
}

int runner_steps_parse(const char *text, RunnerStep *steps, int max, int *bad)
{
    int count = 0;
    if (!steps || max < 1) {
        if (bad) *bad = 0;
        return -1;
    }
    while (text && *text) {
        while (is_blank(*text)) ++text;
        if (!*text) break;
        char word[64];
        const size_t n = copy_word(text, word, sizeof word);
        const int room = n < sizeof word && count + 1 < max;
        if (!room || !parse_step(word, &steps[count])) {
            if (bad) *bad = count;
            return -1;
        }
        ++count;
        text += n;
    }
    memset(&steps[count], 0, sizeof steps[count]);
    steps[count].kind = RUNNER_STEP_END;
    steps[count].note = "end";
    return count;
}

void runner_script_begin(RunnerScript *script, const RunnerScenario *scenario)
{
    memset(script, 0, sizeof *script);
    script->scenario = scenario;
    script->status = RUNNER_RUNNING;
    script->last.owner = RUNNER_OWNER_NONE - 1; /* no owner seen yet: the first view is traced */
    script->last.match = -1;
}

int runner_script_visited(const RunnerScript *script, int owner)
{
    for (size_t i = 0; i < script->visited_count; ++i)
        if (script->visited[i] == owner) return 1;
    return 0;
}

static void observe(RunnerScript *script, const RunnerView *view)
{
    const int same_screen = view->owner == script->last.owner && view->match == script->last.match;
    script->last = *view; /* the level and the screen size change under one screen: kept, not traced */
    if (same_screen) return;
    if (script->traced < RUNNER_TRACE_MAX)
        script->trace[script->traced++] = (RunnerTraceEntry){script->poll, view->owner, view->match, (int)script->step};
    if (view->owner >= 0 && !runner_script_visited(script, view->owner) && script->visited_count < RUNNER_VISITED_MAX)
        script->visited[script->visited_count++] = view->owner;
}

/* One poll of a sweep. The next preview is asked for once the page took the last one and the cursor rested on it as long as the
 * sweep wants. Answers 1 after the last one. */
static int sweep(RunnerScript *script, const RunnerStep *step, const RunnerView *view)
{
    if (script->preview_requested || view->previews <= 0) return 0;
    if (script->preview_next > 0) {
        const int rests = step->arg == RUNNER_MEASURE_FLICK || view->preview_shown;
        script->preview_polls += rests;
        if (script->preview_polls < (step->arg == RUNNER_MEASURE_FLICK ? RUNNER_FLICK_POLLS : RUNNER_SHOW_POLLS)) return 0;
    }
    if (script->preview_next >= view->previews) return 1;
    script->preview_place = script->preview_next++;
    script->preview_requested = 1;
    script->preview_polls = 0;
    return 0;
}

/* A triangle wave of the given period between -amplitude and amplitude. */
static int triangle(unsigned long long t, long long period, int amplitude)
{
    const long long phase = (long long)(t % (unsigned long long)period);
    const long long half = period / 2;
    const long long ramp = phase < half ? phase : period - phase;
    return (int)(-amplitude + (2LL * amplitude * ramp) / half);
}

void runner_combat_pad(int pad, long poll, RunnerPad *out)
{
    memset(out, 0, sizeof *out);
    if (pad < 0 || pad >= RUNNER_PADS || poll < 0) return;
    /* Unsigned: a poll near LONG_MAX plus the pad's phase passes the signed range. */
    const unsigned long long t = (unsigned long long)poll + 37ULL * (unsigned)pad;
    out->x = (int8_t)triangle(t, 90LL + 14LL * pad, 60); /* turn back and forth */
    /* The stick walks (Y forward and back) and turns (X). C up and C down look up and down, so a held C up pitches the
     * view into the ceiling: no combat pad presses either. */
    out->y = (int8_t)((t / 150) % 5 == 4 ? -50 : 70);      /* run forward, back off now and then */
    if ((t / 40) % 3 == 1) out->buttons |= (uint16_t)RUNNER_CL; /* strafe left */
    if ((t / 55) % 4 == 2) out->buttons |= (uint16_t)RUNNER_CR; /* strafe right */
    if (t % 30 < 22) out->buttons |= (uint16_t)RUNNER_Z;        /* fire in bursts */
    if (t % 120 == 60) out->buttons |= (uint16_t)RUNNER_R;      /* jump */
    if (t % 240 == 10) out->buttons |= (uint16_t)RUNNER_A;      /* next weapon */
    if (t % 240 == 130) out->buttons |= (uint16_t)RUNNER_B;     /* previous weapon */
}

static void fail(RunnerScript *script, const RunnerStep *step, const RunnerView *view, const char *why)
{
    script->status = RUNNER_FAILED;
    script->measuring = 0;
    Com_Text(script->failure, sizeof script->failure, "step %zu (%s): %s after %lld polls, owner %d, match %d",
             script->step + 1, step->note ? step->note : "", why, script->step_poll, view->owner, view->match);
}

static void next(RunnerScript *script)
{
    ++script->step;
    script->step_poll = 0;
}

static int plays(const RunnerStep *step, int pad)
{
    const unsigned mask = step->pads ? step->pads : 1u;
    return ((mask >> (unsigned)pad) & 1U) != 0U;
}

/* What is wrong after a pass over the first mode. */
static const char *primary_fault(const RunnerArms *seat, unsigned needs, int condition)
{
    const int needs_ammo = (needs & (unsigned)RUNNER_PRIMARY_AMMO) != 0;
    const bool dry = condition == RUNNER_ARMS_EMPTY && needs_ammo;
    const bool fired = seat->primary || seat->alternate;
    if (dry)
        return fired ? "fired with no ammunition" : NULL;
    /* The spawns decide whether an opponent stands in its sight, so it may fire or wait. */
    if (!seat->primary) return needs & (unsigned)RUNNER_PRIMARY_TARGET ? NULL : "did not fire";
    return needs_ammo && !seat->spent ? "fired without spending ammunition" : NULL;
}

/* What is wrong with a pinned weapon after a pass over its alternate mode, or NULL. */
static const char *alternate_fault(const RunnerArms *seat, unsigned needs, int condition)
{
    const bool locked = condition == RUNNER_ARMS_LOCKED && !(needs & (unsigned)RUNNER_ALTERNATE_OPEN);
    if (!(needs & (unsigned)RUNNER_ALTERNATE)) return seat->alternate ? "entered a mode it does not have" : NULL;
    if (locked) return seat->alternate ? "entered its locked alternate mode" : NULL;
    if (condition == RUNNER_ARMS_SHORT && (needs & (unsigned)RUNNER_ALTERNATE_AMMO))
        return seat->alternate ? "entered its alternate mode one round short" : NULL;
    return seat->alternate ? NULL : "never entered its alternate mode";
}

/* What is wrong with a pinned weapon after a pass over one of its modes, or NULL. */
static const char *arms_fault(const RunnerArms *seat, unsigned needs, int condition, int alternate)
{
    if (!seat->seated || !seat->held) return "never held its weapon";
    if (condition == RUNNER_ARMS_LOCKED && seat->unlocked) return "has its alternate mode unlocked";
    if (alternate) return alternate_fault(seat, needs, condition);
    return primary_fault(seat, needs, condition);
}

/* Whether every player of the match has had its pinned weapon raised and idle since the pads came to rest. */
static int arms_ready(const RunnerScript *script, const RunnerView *view)
{
    for (int seat = 0; seat < script->scenario->match.humans && seat < RUNNER_SEATS; ++seat)
        if (!view->arms || !view->arms[seat].ready) return 0;
    return 1;
}

/* Fails the script on the first seat whose weapon broke the rules of the check. Answers 0 when the script stays. */
static int arms_check(RunnerScript *script, const RunnerStep *step, const RunnerView *view)
{
    const RunnerMatch *match = &script->scenario->match;
    int down = 0;
    for (int seat = 0; view->arms && seat < match->humans && seat < RUNNER_SEATS; ++seat) down += view->arms[seat].down;
    if (down) {
        /* A player who was shot could not work its weapon, so neither a shot nor a refusal counts: run the pass again. */
        if (++script->arms_repeats > RUNNER_ARMS_REPEATS) {
            fail(script, step, view, "a player was shot down in every try,");
            return 0;
        }
        size_t back = script->step;
        while (back > 0 && script->scenario->steps[back].kind != RUNNER_STEP_ARMS) --back;
        if (script->scenario->steps[back].kind != RUNNER_STEP_ARMS) {
            fail(script, step, view, "a player was shot down with no weapon check to begin again,");
            return 0;
        }
        script->step = back;
        script->step_poll = 0;
        return 0;
    }
    script->arms_repeats = 0;
    for (int seat = 0; seat < match->humans && seat < RUNNER_SEATS; ++seat) {
        const int weapon = match->loadouts[seat];
        const char *fault = "is not reported by the game";
        if (view->arms) {
            const RunnerArms *arms = &view->arms[seat];
            const unsigned needs = weapon < RUNNER_WEAPONS ? runner_weapon_needs(weapon) : arms->needs;
            fault = arms_fault(arms, needs, script->arms_condition, step->kind == RUNNER_STEP_ARMS_ALTERNATE);
        }
        if (fault) {
            const char *name = runner_weapon_name(weapon);
            char why[160];
            Com_Text(why, sizeof why, "seat %d with weapon %d %s %s,", seat, weapon, name ? name : "?", fault);
            fail(script, step, view, why);
            return 0;
        }
    }
    return 1;
}

/* One poll of a step. True when the next step runs in the same poll, false when the poll ends here. */
typedef bool (*StepFn)(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS]);

static bool pass_step(RunnerScript *script)
{
    next(script);
    return true;
}

/* Waits one more poll for a step, and fails it when it waited for all of its polls. */
static bool keep_waiting(RunnerScript *script, const RunnerStep *step, const RunnerView *view, const char *why)
{
    if (++script->step_poll > step->polls) fail(script, step, view, why);
    return false;
}

static void press_pads(const RunnerStep *step, RunnerPad pads[RUNNER_PADS])
{
    for (int p = 0; p < RUNNER_PADS; ++p)
        if (plays(step, p)) pads[p].buttons = step->buttons;
}

static bool poll_end(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)step, (void)view, (void)pads;
    script->status = RUNNER_PASSED;
    script->measuring = 0;
    return false;
}

static bool poll_start(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)step, (void)view, (void)pads;
    script->match_requested = 1;
    return pass_step(script);
}

static bool poll_cheats(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)step, (void)view, (void)pads;
    script->cheats_requested = 1;
    return pass_step(script);
}

static bool poll_end_round(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)view, (void)pads;
    script->round_end_requested = step->arg;
    return pass_step(script);
}

static bool poll_arms(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    script->arms_condition = step->arg;
    if (step->arg == RUNNER_ARMS_NONE) return pass_step(script);
    if (script->step_poll == 0) script->arms_restart = 1;
    ++script->step_poll;
    if (script->step_poll <= RUNNER_ARMS_SETTLE || !arms_ready(script, view)) {
        if (script->step_poll > step->polls) fail(script, step, view, "a pinned weapon was never ready,");
        return false;
    }
    script->arms_restart = 1;
    next(script);
    return false;
}

static bool poll_arms_mode(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    return arms_check(script, step, view) && pass_step(script);
}

static bool poll_advance(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    if (view->owner == step->arg) return pass_step(script);
    if (script->step_poll >= step->polls) {
        fail(script, step, view, "timed out");
        return false;
    }
    if (script->step_poll % RUNNER_TAP_POLLS < RUNNER_TAP_POLLS / 4) press_pads(step, pads);
    ++script->step_poll;
    return false;
}

static bool poll_owner(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    return view->owner == step->arg ? pass_step(script) : keep_waiting(script, step, view, "timed out");
}

static bool poll_match(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    return view->match == step->arg ? pass_step(script) : keep_waiting(script, step, view, "timed out");
}

static bool poll_level(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    const bool reached = view->match && view->level == step->arg;
    return reached ? pass_step(script) : keep_waiting(script, step, view, "timed out");
}

static bool poll_boss(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    const int bit = step->arg - RUNNER_BOSS_KIND_FIRST;
    const bool known = bit >= 0 && bit < RUNNER_BOSS_KINDS && view->match;
    if (known && ((view->boss_kinds >> (unsigned)bit) & 1U)) return pass_step(script);
    return keep_waiting(script, step, view, "the stage opponent kind never came,");
}

static bool poll_bots(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    if (view->match && view->bots == step->arg) return pass_step(script);
    char why[96];
    Com_Text(why, sizeof why, "the match seats %d bots, not %d,", view->match ? view->bots : 0, (int)step->arg);
    fail(script, step, view, why);
    return false;
}

static bool poll_chickens(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    if (view->chickens == step->arg && view->chickens_apart == step->arg) return pass_step(script);
    char why[96];
    Com_Text(why, sizeof why, "the level holds %d chickens and %d stand apart, not %d,", view->chickens, view->chickens_apart,
             (int)step->arg);
    return keep_waiting(script, step, view, why);
}

static bool poll_shot(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    if (script->step_poll == 0) script->shot_requested = 1 + (int)step->arg;
    if (script->step_poll > 0 && script->shot_requested == 0) return pass_step(script);
    if (++script->step_poll <= step->polls) return false;
    fail(script, step, view, "no picture was taken,");
    return false;
}

static bool poll_screen_mark(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)step, (void)pads;
    script->marked_w = view->screen_w;
    script->marked_h = view->screen_h;
    return pass_step(script);
}

static bool poll_screen_same(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    if (view->screen_w == script->marked_w && view->screen_h == script->marked_h) return pass_step(script);
    if (++script->step_poll > step->polls) {
        char why[96];
        Com_Text(why, sizeof why, "the game's screen is %dx%d, not the marked %dx%d,", view->screen_w,
                 view->screen_h, script->marked_w, script->marked_h);
        fail(script, step, view, why);
    }
    return false;
}

/* The game opens and closes the console when it pumps the input of a frame, and a slow frame holds several ticks, so each
 * key is asked for only once the console shows that the one before it arrived. Text typed at a closed console is lost. */
static bool poll_console(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    if (script->step_poll == 0) {
        if (view->console_open) {
            fail(script, step, view, "the console was open before its line,");
            return false;
        }
        script->console_text = step->note;
        script->console_requested = RUNNER_CONSOLE_TOGGLE;
        script->console_line_asked = 0;
    } else if (!script->console_line_asked) {
        if (view->console_open) {
            script->console_requested = RUNNER_CONSOLE_LINE;
            script->console_line_asked = 1;
        }
    } else if (!view->console_open) {
        return pass_step(script);
    }
    if (++script->step_poll > step->polls) {
        script->console_requested = RUNNER_CONSOLE_IDLE;
        fail(script, step, view,
             script->console_line_asked ? "the console did not close after its line," : "the console did not open,");
    }
    return false;
}

static bool poll_seated(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)pads;
    if (!view->seated_known) return keep_waiting(script, step, view, "the game seated no match,");
    const RunnerMatch *want = &script->scenario->match;
    const bool seats = view->seated_humans == want->humans && view->seated_bots == want->bots;
    const bool kind = want->start != RUNNER_QUICKMATCH || view->seated_kind == want->kind;
    if (view->seated_level == want->level && seats && kind) return pass_step(script);
    char why[256]; /* eight numbers of up to 11 characters and the words around them */
    Com_Text(why, sizeof why, "the game seated %d humans and %d bots on level %d, mode %d, not %d, %d, %d and %d,",
             view->seated_humans, view->seated_bots, view->seated_level, view->seated_kind, want->humans, want->bots,
             want->level, want->kind);
    fail(script, step, view, why);
    return false;
}

static bool poll_press(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)view;
    if (script->step_poll >= (long long)step->polls + step->arg && script->step_poll >= step->polls) return pass_step(script);
    if (script->step_poll < step->polls) press_pads(step, pads);
    ++script->step_poll;
    return false;
}

static bool poll_stick(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)view;
    if (script->step_poll >= step->polls) return pass_step(script);
    for (int p = 0; p < RUNNER_PADS; ++p)
        if (plays(step, p)) {
            pads[p].x = (int8_t)((uint32_t)step->arg >> 8U);
            pads[p].y = (int8_t)((uint32_t)step->arg & 0xFFU);
        }
    ++script->step_poll;
    return false;
}

static bool poll_idle(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    (void)view, (void)pads;
    if (script->step_poll >= step->polls) return pass_step(script);
    ++script->step_poll;
    return false;
}

/* Fights with every pad of the step, only while a match runs: a menu between rounds gets neutral pads. So does a one player
 * match, whose human seat the bot AI drives. */
static void fight(const RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    if (!view->match || runner_match_bot_pilot(&script->scenario->match)) return;
    for (int p = 0; p < RUNNER_PADS; ++p)
        if (plays(step, p)) runner_combat_pad(p, script->poll, &pads[p]);
}

static bool poll_combat(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    const bool until_owner = step->arg != 0;
    if (until_owner && view->owner == step->arg) return pass_step(script);
    if (script->step_poll >= step->polls) {
        if (until_owner) {
            fail(script, step, view, "timed out");
            return false;
        }
        script->measuring = 0;
        return pass_step(script);
    }
    fight(script, step, view, pads);
    ++script->step_poll;
    return false;
}

static bool poll_measure(RunnerScript *script, const RunnerStep *step, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    const bool sweeps = step->arg == RUNNER_MEASURE_FLICK || step->arg == RUNNER_MEASURE_SHOW;
    if (script->step_poll >= step->polls) {
        if (sweeps) {
            fail(script, step, view, "timed out");
            return false;
        }
        script->measuring = 0;
        return pass_step(script);
    }
    if (script->step_poll == 0) {
        ++script->window;
        script->preview_next = 0;
    }
    script->measuring = 1;
    if (sweeps) {
        ++script->step_poll;
        if (!sweep(script, step, view)) return false;
        script->measuring = 0;
        return pass_step(script);
    }
    if (step->arg == RUNNER_MEASURE_TAP || step->arg == RUNNER_MEASURE_REST) {
        /* A press, then a release, so each tap is a new press to the screen. */
        const int period = step->arg == RUNNER_MEASURE_REST ? RUNNER_REST_POLLS : RUNNER_TAP_POLLS;
        if (script->step_poll % period < RUNNER_TAP_POLLS / 4) press_pads(step, pads);
    } else if (step->arg == RUNNER_MEASURE_COMBAT) {
        fight(script, step, view, pads);
    }
    ++script->step_poll;
    return false;
}

/* What runs each kind of step. */
static const StepFn step_polls[] = {
    [RUNNER_STEP_END] = poll_end,
    [RUNNER_STEP_START] = poll_start,
    [RUNNER_STEP_CHEATS] = poll_cheats,
    [RUNNER_STEP_END_ROUND] = poll_end_round,
    [RUNNER_STEP_ARMS] = poll_arms,
    [RUNNER_STEP_ARMS_PRIMARY] = poll_arms_mode,
    [RUNNER_STEP_ARMS_ALTERNATE] = poll_arms_mode,
    [RUNNER_STEP_ADVANCE] = poll_advance,
    [RUNNER_STEP_OWNER] = poll_owner,
    [RUNNER_STEP_MATCH] = poll_match,
    [RUNNER_STEP_LEVEL] = poll_level,
    [RUNNER_STEP_BOSS] = poll_boss,
    [RUNNER_STEP_BOTS] = poll_bots,
    [RUNNER_STEP_CHICKENS] = poll_chickens,
    [RUNNER_STEP_SHOT] = poll_shot,
    [RUNNER_STEP_SCREEN_MARK] = poll_screen_mark,
    [RUNNER_STEP_SCREEN_SAME] = poll_screen_same,
    [RUNNER_STEP_CONSOLE] = poll_console,
    [RUNNER_STEP_SEATED] = poll_seated,
    [RUNNER_STEP_PRESS] = poll_press,
    [RUNNER_STEP_STICK] = poll_stick,
    [RUNNER_STEP_IDLE] = poll_idle,
    [RUNNER_STEP_COMBAT] = poll_combat,
    [RUNNER_STEP_MEASURE] = poll_measure,
};

void runner_script_poll(RunnerScript *script, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    memset(pads, 0, sizeof(RunnerPad) * RUNNER_PADS);
    observe(script, view);
    ++script->poll;
    /* Steps that only wait or ask take no poll of their own, so a chain of them runs in one poll. */
    for (int guard = 0; script->status == RUNNER_RUNNING && guard < 64; ++guard) {
        const RunnerStep *step = &script->scenario->steps[script->step];
        const size_t kind = (size_t)step->kind;
        const StepFn run = kind < sizeof step_polls / sizeof step_polls[0] ? step_polls[kind] : NULL;
        if (!run) {
            fail(script, step, view, "unknown step");
            return;
        }
        if (!run(script, step, view, pads)) return;
    }
}
