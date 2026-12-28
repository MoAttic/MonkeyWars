/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cl_runner_script.h"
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
    if (end == from || errno == ERANGE || *end != stop || value < lo || value > hi) return 0;
    *out = value;
    *at = stop ? end + 1 : end;
    return 1;
}

/* The pad mask after the '@' of a press: hexadecimal 1 to F. */
static int parse_mask(const char *text, unsigned *mask)
{
    if (!isxdigit((unsigned char)*text)) return 0;
    char *end = NULL;
    const unsigned long value = strtoul(text, &end, 16);
    if (*end || !value || value > 0xFUL) return 0;
    *mask = (unsigned)value;
    return 1;
}

static int parse_step(const char *word, RunnerStep *step)
{
    char key[16];
    const char *value = strchr(word, '=');
    size_t length = value ? (size_t)(value - word) : strlen(word);
    if (length >= sizeof key) return 0;
    memcpy(key, word, length);
    key[length] = 0;
    if (value) ++value;
    memset(step, 0, sizeof *step);
    step->pads = 1;
    step->note = "scripted step";
    long a = 0, b = 0;
    if (!value) {
        if (!strcmp(key, "start")) step->kind = RUNNER_STEP_START;
        else if (!strcmp(key, "cheats")) step->kind = RUNNER_STEP_CHEATS;
        else if (!strcmp(key, "timeup")) step->kind = RUNNER_STEP_END_ROUND, step->arg = RUNNER_END_TIME_UP;
        else if (!strcmp(key, "win")) step->kind = RUNNER_STEP_END_ROUND, step->arg = RUNNER_END_WIN;
        else if (!strcmp(key, "seated")) step->kind = RUNNER_STEP_SEATED, step->polls = 6000;
        else if (!strcmp(key, "mark")) step->kind = RUNNER_STEP_SCREEN_MARK;
        else if (!strcmp(key, "same")) step->kind = RUNNER_STEP_SCREEN_SAME, step->polls = 240;
        else return 0;
        return 1;
    }
    if (!strcmp(key, "press")) {
        const char *at = strchr(value, '@');
        unsigned mask = 1;
        if (at && !parse_mask(at + 1, &mask)) return 0;
        if (!parse_buttons(value, at ? (size_t)(at - value) : strlen(value), &step->buttons)) return 0;
        step->kind = RUNNER_STEP_PRESS, step->pads = (uint8_t)mask, step->polls = 12, step->arg = 4;
        return 1;
    }
    if (!strcmp(key, "stick")) {
        long polls = 0;
        if (!take_number(&value, ',', -128, 127, &a) || !take_number(&value, ':', -128, 127, &b) ||
            !take_number(&value, 0, 1, INT32_MAX, &polls))
            return 0;
        step->kind = RUNNER_STEP_STICK;
        step->arg = (int32_t)((((uint32_t)a & 0xFFU) << 8U) | ((uint32_t)b & 0xFFU));
        step->polls = (int32_t)polls;
        return 1;
    }
    if (!take_number(&value, 0, INT32_MIN, INT32_MAX, &a)) return 0;
    step->polls = (int32_t)a;
    if (!strcmp(key, "owner")) {
        step->kind = RUNNER_STEP_OWNER, step->arg = (int32_t)a, step->polls = 2400;
    } else if (!strcmp(key, "match") && (a == 0 || a == 1)) {
        step->kind = RUNNER_STEP_MATCH, step->arg = (int32_t)a, step->polls = 6000;
    } else if (!strcmp(key, "level") && a >= 0 && a < RUNNER_LEVELS) {
        step->kind = RUNNER_STEP_LEVEL, step->arg = (int32_t)a, step->polls = 6000;
    } else if (!strcmp(key, "boss") && a >= RUNNER_BOSS_KIND_FIRST && a < RUNNER_BOSS_KIND_FIRST + RUNNER_BOSS_KINDS) {
        step->kind = RUNNER_STEP_BOSS, step->arg = (int32_t)a, step->polls = 6000;
    } else if (!strcmp(key, "bots") && a >= 0 && a <= RUNNER_SLOTS) {
        step->kind = RUNNER_STEP_BOTS, step->arg = (int32_t)a, step->polls = 0;
    } else if (a > 0 && !strcmp(key, "idle")) {
        step->kind = RUNNER_STEP_IDLE;
    } else if (a > 0 && !strcmp(key, "combat")) {
        step->kind = RUNNER_STEP_COMBAT, step->pads = 0xF;
    } else if (a > 0 && !strcmp(key, "measure")) {
        step->kind = RUNNER_STEP_MEASURE, step->pads = 0xF, step->arg = 1;
    } else if (a > 0 && !strcmp(key, "flick")) {
        step->kind = RUNNER_STEP_MEASURE, step->arg = RUNNER_MEASURE_FLICK;
    } else if (a > 0 && !strcmp(key, "show")) {
        step->kind = RUNNER_STEP_MEASURE, step->arg = RUNNER_MEASURE_SHOW;
    } else {
        return 0;
    }
    return 1;
}

int runner_steps_parse(const char *text, RunnerStep *steps, int max, int *bad)
{
    int count = 0, index = 0;
    if (!steps || max < 1) {
        if (bad) *bad = 0;
        return -1;
    }
    while (text && *text) {
        while (*text == ' ' || *text == '\t' || *text == '\n') ++text;
        if (!*text) break;
        char word[64];
        size_t n = 0;
        while (text[n] && text[n] != ' ' && text[n] != '\t' && text[n] != '\n') ++n;
        int parsed = n < sizeof word && count + 1 < max;
        if (parsed) {
            memcpy(word, text, n);
            word[n] = 0;
            parsed = parse_step(word, &steps[count]);
        }
        if (!parsed) {
            if (bad) *bad = index;
            return -1;
        }
        ++count;
        ++index;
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
    (void)snprintf(script->failure, sizeof script->failure, "step %zu (%s): %s after %lld polls, owner %d, match %d",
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

/* What is wrong with a pinned weapon after a pass over one of its modes, or NULL. */
static const char *arms_fault(const RunnerArms *seat, unsigned needs, int condition, int alternate)
{
    if (!seat->seated || !seat->held) return "never held its weapon";
    if (condition == RUNNER_ARMS_LOCKED && seat->unlocked) return "has its alternate mode unlocked";
    if (!alternate) {
        if (condition == RUNNER_ARMS_EMPTY && (needs & (unsigned)RUNNER_PRIMARY_AMMO))
            return seat->primary || seat->alternate ? "fired with no ammunition" : NULL;
        /* The spawns decide whether an opponent stands in its sight, so it may fire or wait. */
        if (!seat->primary) return needs & (unsigned)RUNNER_PRIMARY_TARGET ? NULL : "did not fire";
        return (needs & (unsigned)RUNNER_PRIMARY_AMMO) && !seat->spent ? "fired without spending ammunition" : NULL;
    }
    if (!(needs & (unsigned)RUNNER_ALTERNATE)) return seat->alternate ? "entered a mode it does not have" : NULL;
    if (condition == RUNNER_ARMS_LOCKED) return seat->alternate ? "entered its locked alternate mode" : NULL;
    if (condition == RUNNER_ARMS_SHORT && (needs & (unsigned)RUNNER_ALTERNATE_AMMO))
        return seat->alternate ? "entered its alternate mode one round short" : NULL;
    return seat->alternate ? NULL : "never entered its alternate mode";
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
        const char *fault = !view->arms ? "is not reported by the game"
                                        : arms_fault(&view->arms[seat], runner_weapon_needs(weapon),
                                                     script->arms_condition, step->kind == RUNNER_STEP_ARMS_ALTERNATE);
        if (fault) {
            const char *name = runner_weapon_name(weapon);
            char why[160];
            (void)snprintf(why, sizeof why, "seat %d with weapon %d %s %s,", seat, weapon, name ? name : "?", fault);
            fail(script, step, view, why);
            return 0;
        }
    }
    return 1;
}

void runner_script_poll(RunnerScript *script, const RunnerView *view, RunnerPad pads[RUNNER_PADS])
{
    memset(pads, 0, sizeof(RunnerPad) * RUNNER_PADS);
    observe(script, view);
    ++script->poll;
    /* Steps that only wait or ask take no poll of their own, so a chain of them runs in one poll. */
    for (int guard = 0; script->status == RUNNER_RUNNING && guard < 64; ++guard) {
        const RunnerStep *step = &script->scenario->steps[script->step];
        switch ((RunnerStepKind)step->kind) {
        case RUNNER_STEP_END:
            script->status = RUNNER_PASSED;
            script->measuring = 0;
            return;
        case RUNNER_STEP_START:
            script->match_requested = 1;
            next(script);
            continue;
        case RUNNER_STEP_CHEATS:
            script->cheats_requested = 1;
            next(script);
            continue;
        case RUNNER_STEP_END_ROUND:
            script->round_end_requested = step->arg;
            next(script);
            continue;
        case RUNNER_STEP_ARMS:
            script->arms_condition = step->arg;
            if (step->arg == RUNNER_ARMS_NONE) {
                next(script);
                continue;
            }
            if (script->step_poll == 0) script->arms_restart = 1;
            ++script->step_poll;
            if (script->step_poll <= RUNNER_ARMS_SETTLE || !arms_ready(script, view)) {
                if (script->step_poll > step->polls) fail(script, step, view, "a pinned weapon was never ready,");
                return;
            }
            script->arms_restart = 1;
            next(script);
            return;
        case RUNNER_STEP_ARMS_PRIMARY:
        case RUNNER_STEP_ARMS_ALTERNATE:
            if (!arms_check(script, step, view)) return;
            next(script);
            continue;
        case RUNNER_STEP_ADVANCE:
            if (view->owner == step->arg) {
                next(script);
                continue;
            }
            if (script->step_poll >= step->polls) {
                fail(script, step, view, "timed out");
                return;
            }
            if (script->step_poll % RUNNER_TAP_POLLS < RUNNER_TAP_POLLS / 4)
                for (int p = 0; p < RUNNER_PADS; ++p)
                    if (plays(step, p)) pads[p].buttons = step->buttons;
            ++script->step_poll;
            return;
        case RUNNER_STEP_OWNER:
        case RUNNER_STEP_MATCH:
        case RUNNER_STEP_LEVEL: {
            bool reached;
            if (step->kind == RUNNER_STEP_OWNER)
                reached = view->owner == step->arg;
            else if (step->kind == RUNNER_STEP_MATCH)
                reached = view->match == step->arg;
            else
                reached = view->match && view->level == step->arg;
            if (reached) {
                next(script);
                continue;
            }
            if (++script->step_poll > step->polls) fail(script, step, view, "timed out");
            return;
        }
        case RUNNER_STEP_BOSS: {
            const int bit = step->arg - RUNNER_BOSS_KIND_FIRST;
            if (bit >= 0 && bit < RUNNER_BOSS_KINDS && view->match && ((view->boss_kinds >> (unsigned)bit) & 1U)) {
                next(script);
                continue;
            }
            if (++script->step_poll > step->polls) fail(script, step, view, "the stage opponent kind never came,");
            return;
        }
        case RUNNER_STEP_BOTS:
            if (!view->match || view->bots != step->arg) {
                char why[96];
                (void)snprintf(why, sizeof why, "the match seats %d bots, not %d,", view->match ? view->bots : 0, (int)step->arg);
                fail(script, step, view, why);
                return;
            }
            next(script);
            continue;
        case RUNNER_STEP_SCREEN_MARK:
            script->marked_w = view->screen_w;
            script->marked_h = view->screen_h;
            next(script);
            continue;
        case RUNNER_STEP_SCREEN_SAME:
            if (view->screen_w == script->marked_w && view->screen_h == script->marked_h) {
                next(script);
                continue;
            }
            if (++script->step_poll > step->polls) {
                char why[96];
                (void)snprintf(why, sizeof why, "the game's screen is %dx%d, not the marked %dx%d,", view->screen_w,
                               view->screen_h, script->marked_w, script->marked_h);
                fail(script, step, view, why);
            }
            return;
        case RUNNER_STEP_CONSOLE:
            /* The first poll asks; the taker types the line and clears the request, and the step passes on the next poll. */
            if (script->step_poll == 0) {
                script->console_text = step->note;
                script->console_requested = 1;
            } else if (!script->console_requested) {
                next(script);
                continue;
            }
            if (++script->step_poll > step->polls) {
                script->console_requested = 0;
                fail(script, step, view, "the console line was not taken,");
            }
            return;
        case RUNNER_STEP_SEATED: {
            const RunnerMatch *want = &script->scenario->match;
            if (!view->seated_known) {
                if (++script->step_poll > step->polls) fail(script, step, view, "the game seated no match,");
                return;
            }
            const int kind_matters = want->start == RUNNER_QUICKMATCH;
            if (view->seated_level != want->level || view->seated_humans != want->humans ||
                view->seated_bots != want->bots || (kind_matters && view->seated_kind != want->kind)) {
                char why[256]; /* eight numbers of up to 11 characters and the words around them */
                (void)snprintf(why, sizeof why,
                               "the game seated %d humans and %d bots on level %d, mode %d, not %d, %d, %d and %d,",
                               view->seated_humans, view->seated_bots, view->seated_level, view->seated_kind,
                               want->humans, want->bots, want->level, want->kind);
                fail(script, step, view, why);
                return;
            }
            next(script);
            continue;
        }
        case RUNNER_STEP_PRESS:
            if (script->step_poll < step->polls) {
                for (int p = 0; p < RUNNER_PADS; ++p)
                    if (plays(step, p)) pads[p].buttons = step->buttons;
            } else if (script->step_poll >= (long long)step->polls + step->arg) {
                next(script);
                continue;
            }
            ++script->step_poll;
            return;
        case RUNNER_STEP_STICK:
        case RUNNER_STEP_IDLE:
            if (script->step_poll >= step->polls) {
                next(script);
                continue;
            }
            if (step->kind == RUNNER_STEP_STICK)
                for (int p = 0; p < RUNNER_PADS; ++p)
                    if (plays(step, p)) {
                        pads[p].x = (int8_t)((uint32_t)step->arg >> 8U);
                        pads[p].y = (int8_t)((uint32_t)step->arg & 0xFFU);
                    }
            ++script->step_poll;
            return;
        case RUNNER_STEP_COMBAT:
        case RUNNER_STEP_MEASURE: {
            const int until_owner = step->kind == RUNNER_STEP_COMBAT && step->arg != 0;
            const int of_previews = step->arg == RUNNER_MEASURE_FLICK || step->arg == RUNNER_MEASURE_SHOW;
            const int sweeps = step->kind == RUNNER_STEP_MEASURE && of_previews;
            if (until_owner && view->owner == step->arg) {
                next(script);
                continue;
            }
            if (script->step_poll >= step->polls) {
                if (until_owner || sweeps) {
                    fail(script, step, view, "timed out");
                    return;
                }
                script->measuring = 0;
                next(script);
                continue;
            }
            if (step->kind == RUNNER_STEP_MEASURE) {
                if (script->step_poll == 0) {
                    ++script->window;
                    script->preview_next = 0;
                }
                script->measuring = 1;
            }
            if (sweeps) {
                ++script->step_poll;
                if (!sweep(script, step, view)) return;
                script->measuring = 0;
                next(script);
                continue;
            }
            if (step->kind == RUNNER_STEP_MEASURE && (step->arg == RUNNER_MEASURE_TAP || step->arg == RUNNER_MEASURE_REST)) {
                /* A press, then a release, so each tap is a new press to the screen. */
                const int period = step->arg == RUNNER_MEASURE_REST ? RUNNER_REST_POLLS : RUNNER_TAP_POLLS;
                if (script->step_poll % period < RUNNER_TAP_POLLS / 4)
                    for (int p = 0; p < RUNNER_PADS; ++p)
                        if (plays(step, p)) pads[p].buttons = step->buttons;
                ++script->step_poll;
                return;
            }
            const int combat = step->kind == RUNNER_STEP_COMBAT || step->arg == RUNNER_MEASURE_COMBAT;
            /* Combat only while a match runs: a menu between rounds gets neutral pads. So does a one player match, whose
             * human seat the bot AI drives. */
            if (combat && view->match && !runner_match_bot_pilot(&script->scenario->match))
                for (int p = 0; p < RUNNER_PADS; ++p)
                    if (plays(step, p)) runner_combat_pad(p, script->poll, &pads[p]);
            ++script->step_poll;
            return;
        }
        }
        fail(script, step, view, "unknown step");
    }
}
