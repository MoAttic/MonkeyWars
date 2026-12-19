/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "harness_script.h"
#include <stdio.h>
#include <string.h>

static const struct {
    const char *name;
    uint16_t bit;
} button_names[] = {
    {"A", HARNESS_A},   {"B", HARNESS_B},   {"Z", HARNESS_Z},   {"START", HARNESS_START}, {"DU", HARNESS_DU},
    {"DD", HARNESS_DD}, {"DL", HARNESS_DL}, {"DR", HARNESS_DR}, {"L", HARNESS_L},         {"R", HARNESS_R},
    {"CU", HARNESS_CU}, {"CD", HARNESS_CD}, {"CL", HARNESS_CL}, {"CR", HARNESS_CR},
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
        if (length) ++text, --length;
    }
    return *buttons != 0;
}

static int parse_step(const char *word, HarnessStep *step)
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
    char tail;
    if (!value) {
        if (!strcmp(key, "start")) step->kind = HARNESS_STEP_START;
        else if (!strcmp(key, "cheats")) step->kind = HARNESS_STEP_CHEATS;
        else if (!strcmp(key, "timeup")) step->kind = HARNESS_STEP_END_ROUND, step->arg = NATIVE_HARNESS_END_TIME_UP;
        else if (!strcmp(key, "win")) step->kind = HARNESS_STEP_END_ROUND, step->arg = NATIVE_HARNESS_END_WIN;
        else if (!strcmp(key, "seated")) step->kind = HARNESS_STEP_SEATED, step->polls = 6000;
        else if (!strcmp(key, "mark")) step->kind = HARNESS_STEP_SCREEN_MARK;
        else if (!strcmp(key, "same")) step->kind = HARNESS_STEP_SCREEN_SAME, step->polls = 240;
        else return 0;
        return 1;
    }
    if (!strcmp(key, "press")) {
        const char *at = strchr(value, '@');
        unsigned mask = 1;
        if (at && (sscanf(at + 1, "%x%c", &mask, &tail) != 1 || !mask || mask > 0xF)) return 0;
        if (!parse_buttons(value, at ? (size_t)(at - value) : strlen(value), &step->buttons)) return 0;
        step->kind = HARNESS_STEP_PRESS, step->pads = (uint8_t)mask, step->polls = 12, step->arg = 4;
        return 1;
    }
    if (!strcmp(key, "stick")) {
        long polls = 0;
        if (sscanf(value, "%ld,%ld:%ld%c", &a, &b, &polls, &tail) != 3 || a < -128 || a > 127 || b < -128 || b > 127 ||
            polls <= 0)
            return 0;
        step->kind = HARNESS_STEP_STICK;
        step->arg = (int32_t)(((a & 0xff) << 8) | (b & 0xff));
        step->polls = (int32_t)polls;
        return 1;
    }
    if (sscanf(value, "%ld%c", &a, &tail) != 1) return 0;
    step->polls = (int32_t)a;
    if (!strcmp(key, "owner")) {
        step->kind = HARNESS_STEP_OWNER, step->arg = (int32_t)a, step->polls = 2400;
    } else if (!strcmp(key, "match") && (a == 0 || a == 1)) {
        step->kind = HARNESS_STEP_MATCH, step->arg = (int32_t)a, step->polls = 6000;
    } else if (!strcmp(key, "level") && a >= 0 && a < HARNESS_LEVELS) {
        step->kind = HARNESS_STEP_LEVEL, step->arg = (int32_t)a, step->polls = 6000;
    } else if (!strcmp(key, "shot") && a >= 0 && a < 1000) {
        step->kind = HARNESS_STEP_SHOT, step->arg = (int32_t)a, step->polls = 600;
    } else if (!strcmp(key, "boss") && a >= HARNESS_BOSS_KIND_FIRST && a < HARNESS_BOSS_KIND_FIRST + HARNESS_BOSS_KINDS) {
        step->kind = HARNESS_STEP_BOSS, step->arg = (int32_t)a, step->polls = 6000;
    } else if (a <= 0) {
        return 0;
    } else if (!strcmp(key, "idle")) {
        step->kind = HARNESS_STEP_IDLE;
    } else if (!strcmp(key, "combat")) {
        step->kind = HARNESS_STEP_COMBAT, step->pads = 0xF;
    } else if (!strcmp(key, "measure")) {
        step->kind = HARNESS_STEP_MEASURE, step->pads = 0xF, step->arg = 1;
    } else {
        return 0;
    }
    return 1;
}

int harness_steps_parse(const char *text, HarnessStep *steps, int max, int *bad)
{
    int count = 0, index = 0;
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
    steps[count].kind = HARNESS_STEP_END;
    steps[count].note = "end";
    return count;
}

void harness_script_begin(HarnessScript *script, const HarnessScenario *scenario)
{
    memset(script, 0, sizeof *script);
    script->scenario = scenario;
    script->status = HARNESS_RUNNING;
    script->last.owner = HARNESS_OWNER_NONE - 1; /* no owner seen yet: the first view is traced */
    script->last.match = -1;
}

int harness_script_visited(const HarnessScript *script, int owner)
{
    for (size_t i = 0; i < script->visited_count; ++i)
        if (script->visited[i] == owner) return 1;
    return 0;
}

static void observe(HarnessScript *script, const HarnessView *view)
{
    const int same_screen = view->owner == script->last.owner && view->match == script->last.match;
    script->last = *view; /* the level and the screen size change under one screen: kept, not traced */
    if (same_screen) return;
    if (script->traced < HARNESS_TRACE_MAX)
        script->trace[script->traced++] = (HarnessTraceEntry){script->poll, view->owner, view->match, (int)script->step};
    if (view->owner >= 0 && !harness_script_visited(script, view->owner) && script->visited_count < HARNESS_VISITED_MAX)
        script->visited[script->visited_count++] = view->owner;
}

/* A triangle wave of the given period between -amplitude and amplitude. */
static int triangle(long t, long period, int amplitude)
{
    const long phase = t % period;
    const long half = period / 2;
    const long ramp = phase < half ? phase : period - phase;
    return (int)(-amplitude + (2 * amplitude * ramp) / half);
}

void harness_combat_pad(int pad, long poll, HarnessPad *out)
{
    const long t = poll + 37L * pad;
    memset(out, 0, sizeof *out);
    out->x = (int8_t)triangle(t, 90 + 14 * pad, 60);      /* turn back and forth */
    /* The stick walks (Y forward and back) and turns (X). C up and C down look up and down, so a held C up pitches the
     * view into the ceiling: no combat pad presses either. */
    out->y = (int8_t)((t / 150) % 5 == 4 ? -50 : 70);      /* run forward, back off now and then */
    if ((t / 40) % 3 == 1) out->buttons |= HARNESS_CL;     /* strafe left */
    if ((t / 55) % 4 == 2) out->buttons |= HARNESS_CR;     /* strafe right */
    if (t % 30 < 22) out->buttons |= HARNESS_Z;            /* fire in bursts */
    if (t % 120 == 60) out->buttons |= HARNESS_R;          /* jump */
    if (t % 240 == 10) out->buttons |= HARNESS_A;          /* next weapon */
    if (t % 240 == 130) out->buttons |= HARNESS_B;         /* previous weapon */
}

static void fail(HarnessScript *script, const HarnessStep *step, const HarnessView *view, const char *why)
{
    script->status = HARNESS_FAILED;
    script->measuring = 0;
    snprintf(script->failure, sizeof script->failure, "step %zu (%s): %s after %ld polls, owner %d, match %d",
             script->step + 1, step->note ? step->note : "", why, script->step_poll, view->owner, view->match);
}

static void next(HarnessScript *script)
{
    ++script->step;
    script->step_poll = 0;
}

static int plays(const HarnessStep *step, int pad)
{
    const unsigned mask = step->pads ? step->pads : 1u;
    return (mask >> pad) & 1u;
}

void harness_script_poll(HarnessScript *script, const HarnessView *view, HarnessPad pads[HARNESS_PADS])
{
    memset(pads, 0, sizeof(HarnessPad) * HARNESS_PADS);
    observe(script, view);
    ++script->poll;
    /* Steps that only wait or ask take no poll of their own, so a chain of them runs in one poll. */
    for (int guard = 0; script->status == HARNESS_RUNNING && guard < 64; ++guard) {
        const HarnessStep *step = &script->scenario->steps[script->step];
        switch ((HarnessStepKind)step->kind) {
        case HARNESS_STEP_END:
            script->status = HARNESS_PASSED;
            script->measuring = 0;
            return;
        case HARNESS_STEP_START:
            script->match_requested = 1;
            next(script);
            continue;
        case HARNESS_STEP_CHEATS:
            script->cheats_requested = 1;
            next(script);
            continue;
        case HARNESS_STEP_END_ROUND:
            script->round_end_requested = step->arg;
            next(script);
            continue;
        case HARNESS_STEP_ADVANCE:
            if (view->owner == step->arg) {
                next(script);
                continue;
            }
            if (script->step_poll >= step->polls) {
                fail(script, step, view, "timed out");
                return;
            }
            if (script->step_poll % HARNESS_TAP_POLLS < HARNESS_TAP_POLLS / 4)
                for (int p = 0; p < HARNESS_PADS; ++p)
                    if (plays(step, p)) pads[p].buttons = step->buttons;
            ++script->step_poll;
            return;
        case HARNESS_STEP_OWNER:
        case HARNESS_STEP_MATCH:
        case HARNESS_STEP_LEVEL: {
            const int reached = step->kind == HARNESS_STEP_OWNER   ? view->owner == step->arg
                                : step->kind == HARNESS_STEP_MATCH ? view->match == step->arg
                                                                   : view->match && view->level == step->arg;
            if (reached) {
                next(script);
                continue;
            }
            if (++script->step_poll > step->polls) fail(script, step, view, "timed out");
            return;
        }
        case HARNESS_STEP_BOSS: {
            const int bit = step->arg - HARNESS_BOSS_KIND_FIRST;
            if (bit >= 0 && bit < HARNESS_BOSS_KINDS && view->match && ((view->boss_kinds >> bit) & 1u)) {
                next(script);
                continue;
            }
            if (++script->step_poll > step->polls) fail(script, step, view, "the stage opponent kind never came,");
            return;
        }
        case HARNESS_STEP_SCREEN_MARK:
            script->marked_w = view->screen_w;
            script->marked_h = view->screen_h;
            next(script);
            continue;
        case HARNESS_STEP_SCREEN_SAME:
            if (view->screen_w == script->marked_w && view->screen_h == script->marked_h) {
                next(script);
                continue;
            }
            if (++script->step_poll > step->polls) {
                char why[96];
                snprintf(why, sizeof why, "the game's screen is %dx%d, not the marked %dx%d,", view->screen_w,
                         view->screen_h, script->marked_w, script->marked_h);
                fail(script, step, view, why);
            }
            return;
        case HARNESS_STEP_SHOT:
            /* The first poll asks; the taker clears the request once the picture is written (or no shots are kept). */
            if (script->step_poll == 0) {
                script->shot_number = step->arg;
                script->shot_requested = 1;
            } else if (!script->shot_requested) {
                next(script);
                continue;
            }
            if (++script->step_poll > step->polls) {
                script->shot_requested = 0;
                fail(script, step, view, "the shot was not taken,");
            }
            return;
        case HARNESS_STEP_CONSOLE:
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
        case HARNESS_STEP_SEATED: {
            const NativeHarnessMatch *want = &script->scenario->match;
            if (!view->seated_known) {
                if (++script->step_poll > step->polls) fail(script, step, view, "the game seated no match,");
                return;
            }
            const int kind_matters = want->start == NATIVE_HARNESS_QUICKPLAY;
            if (view->seated_level != want->level || view->seated_humans != want->humans ||
                view->seated_bots != want->bots || (kind_matters && view->seated_kind != want->kind)) {
                char why[256]; /* eight numbers of up to 11 characters and the words around them */
                snprintf(why, sizeof why,
                         "the game seated %d humans and %d bots on level %d, mode %d, not %d, %d, %d and %d,",
                         view->seated_humans, view->seated_bots, view->seated_level, view->seated_kind, want->humans,
                         want->bots, want->level, want->kind);
                fail(script, step, view, why);
                return;
            }
            next(script);
            continue;
        }
        case HARNESS_STEP_PRESS:
            if (script->step_poll < step->polls) {
                for (int p = 0; p < HARNESS_PADS; ++p)
                    if (plays(step, p)) pads[p].buttons = step->buttons;
            } else if (script->step_poll >= step->polls + step->arg) {
                next(script);
                continue;
            }
            ++script->step_poll;
            return;
        case HARNESS_STEP_STICK:
        case HARNESS_STEP_IDLE:
            if (script->step_poll >= step->polls) {
                next(script);
                continue;
            }
            if (step->kind == HARNESS_STEP_STICK)
                for (int p = 0; p < HARNESS_PADS; ++p)
                    if (plays(step, p)) {
                        pads[p].x = (int8_t)(step->arg >> 8);
                        pads[p].y = (int8_t)(step->arg & 0xff);
                    }
            ++script->step_poll;
            return;
        case HARNESS_STEP_COMBAT:
        case HARNESS_STEP_MEASURE: {
            const int until_owner = step->kind == HARNESS_STEP_COMBAT && step->arg != 0;
            if (until_owner && view->owner == step->arg) {
                next(script);
                continue;
            }
            if (script->step_poll >= step->polls) {
                if (until_owner) {
                    fail(script, step, view, "timed out");
                    return;
                }
                script->measuring = 0;
                next(script);
                continue;
            }
            if (step->kind == HARNESS_STEP_MEASURE) script->measuring = 1;
            if (step->kind == HARNESS_STEP_MEASURE && step->arg == HARNESS_MEASURE_TAP) {
                /* A press, then a release, so each tap is a new press to the screen. */
                if (script->step_poll % HARNESS_TAP_POLLS < HARNESS_TAP_POLLS / 4)
                    for (int p = 0; p < HARNESS_PADS; ++p)
                        if (plays(step, p)) pads[p].buttons = step->buttons;
                ++script->step_poll;
                return;
            }
            const int combat = step->kind == HARNESS_STEP_COMBAT || step->arg == HARNESS_MEASURE_COMBAT;
            /* Combat only while a match runs: a menu between rounds gets neutral pads. */
            if (combat && view->match)
                for (int p = 0; p < HARNESS_PADS; ++p)
                    if (plays(step, p)) harness_combat_pad(p, script->poll, &pads[p]);
            ++script->step_poll;
            return;
        }
        }
        fail(script, step, view, "unknown step");
    }
}
