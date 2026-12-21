/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_commands.h"
#include "../test_check.h"
#include <string.h>
typedef struct {
    bool locked;
    char calls[5];
    unsigned n;
    S_CommandState *s;
} Trace;
static void lock(void *u) {
    Trace *t = u;
    Test_Check(!t->locked, "fresh auxiliary exclusion");
    t->locked = true;
    t->calls[t->n++] = 'L';
}
static void unlock(void *u) {
    Trace *t = u;
    Test_Check(t->locked, "paired auxiliary release");
    t->locked = false;
    t->calls[t->n++] = 'U';
}
static void select_sample(void *u, int16_t sample) {
    Trace *t = u;
    Test_Check(t->locked && t->s->auxiliary_state == 2 && sample == -7,
               "state2 before signed sample select");
    t->calls[t->n++] = 'S';
}
static void stop(void *u) {
    Trace *t = u;
    t->calls[t->n++] = 'X';
}
int main(void) {
    S_CommandState s = {.auxiliary_sample = -7};
    Trace t = {.s = &s};
    S_AuxiliaryHooks h = {&t, lock, unlock, select_sample, stop};
    Test_Check(S_StopAuxiliary(&s, &h) == S_COMMAND_OK && t.n == 2 &&
                   memcmp(t.calls, "LU", 2) == 0 && s.auxiliary_state == 0,
               "cold auxiliary skips driver under paired exclusion");
    t.n = 0;
    s.auxiliary_state = 2;
    Test_Check(S_StopAuxiliary(&s, &h) == S_COMMAND_OK && t.n == 2, "already stopped skips driver");
    t.n = 0;
    s.auxiliary_state = 1;
    Test_Check(S_StopAuxiliary(&s, &h) == S_COMMAND_OK && t.n == 4 &&
                   memcmp(t.calls, "LSXU", 4) == 0,
               "active auxiliary always selects and stops");
    t.n = 0;
    s.auxiliary_state = 3;
    h.select = 0;
    Test_Check(S_StopAuxiliary(&s, &h) == S_COMMAND_MISSING_AUXILIARY_DRIVER && t.n == 2 &&
                   !t.locked && s.auxiliary_state == 2,
               "unported driver fails after original state write with exclusion released");
    return 0;
}
