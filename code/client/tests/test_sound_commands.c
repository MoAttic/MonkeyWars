/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_commands.h"
#include "../test_check.h"
#include <stdbool.h>
#include <string.h>
typedef struct {
    S_CommandState *state;
    char calls[8];
    unsigned n;
    int key;
    bool locked, completed;
} Trace;
static void lock(void *u) {
    Trace *t = u;
    Test_Check(!t->locked, "single exclusion owner");
    t->locked = true;
    t->calls[t->n++] = 'L';
}
static void unlock(void *u) {
    Trace *t = u;
    Test_Check(t->locked, "unlock acquired owner");
    Test_Check(t->state->state_2b9c == (t->completed ? 0 : 91),
               "word clears only after both children");
    t->locked = false;
    t->calls[t->n++] = 'U';
}
static void voices(void *u, int key) {
    Trace *t = u;
    Test_Check(t->locked && key == t->key && t->state->state_2b9c == 91,
               "voices under exclusion before reset");
    t->calls[t->n++] = 'V';
}
static void emitters(void *u, int key) {
    Trace *t = u;
    Test_Check(t->locked && key == t->key && t->state->state_2b9c == 91,
               "emitters before reset, same key");
    t->calls[t->n++] = 'E';
}
static void auxiliary(void *u) {
    Trace *t = u;
    Test_Check(!t->locked && t->state->state_2b9c == 0, "auxiliary runs after unlock and reset");
    t->calls[t->n++] = 'A';
}
int main(void) {
    S_CommandState state = {.state_2b9c = 91};
    Trace t = {.state = &state, .key = -1, .completed = true};
    S_CommandHooks h = {&t, lock, unlock, voices, emitters, auxiliary};
    Test_Check(S_StopExcept(&state, -1, &h) == S_COMMAND_OK && t.n == 5 && !t.locked &&
                   memcmp(t.calls, "LVEUA", 5) == 0,
               "wildcard stops in original child order under exclusion");
    state.state_2b9c = 91;
    t.n = 0;
    t.key = 42;
    Test_Check(S_StopExcept(&state, 42, &h) == S_COMMAND_OK && t.n == 5,
               "nonwildcard passes unchanged");
    state.state_2b9c = 91;
    t.n = 0;
    t.completed = false;
    h.stop_voices_except = 0;
    Test_Check(S_StopExcept(&state, 42, &h) == S_COMMAND_MISSING_VOICES && t.n == 2 && !t.locked &&
                   memcmp(t.calls, "LU", 2) == 0,
               "missing first child releases native exclusion without clearing state");
    t.n = 0;
    h.stop_voices_except = voices;
    h.stop_emitters_except = 0;
    Test_Check(S_StopExcept(&state, 42, &h) == S_COMMAND_MISSING_EMITTERS && t.n == 3 &&
                   memcmp(t.calls, "LVU", 3) == 0,
               "missing second child is reported after voice stop");
    t.n = 0;
    h.unlock = 0;
    Test_Check(S_StopExcept(&state, 42, &h) == S_COMMAND_MISSING_LOCK && t.n == 0,
               "unpaired native lock cannot run");
    return 0;
}
