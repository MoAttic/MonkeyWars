/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/snd_commands.h"
#include "../test_check.h"
int main(void) {
    S_CommandState s = {0};
    S_ConstructVoices(&s.voices, &s.voice_owner);
    S_ConstructEmitters(&s.emitters);
    Com_ListReset(&s.emitters.available);
    S_Emitter *a = &s.emitters.records[0], *b = &s.emitters.records[1], *c = &s.emitters.records[2],
              *d = &s.emitters.records[3];
    a->mask = 0x1000;
    b->mask = 4;
    d->mask = 0x1001;
    a->key = b->key = d->key = 77;
    Com_ListAppend(&s.emitters.active, &a->link);
    Com_ListAppend(&s.emitters.active, &b->link);
    Com_ListAppend(&s.emitters.active, &d->link);
    Com_ListAppend(&s.emitters.available, &c->link);
    s.voices.slots[0].used = 1;
    s.voices.slots[0].key = 9;
    s.voices.slots[0].mask = 0x1000;
    Test_Check(S_StopMasked(&s, 0x1000, NULL) == S_VOICES_MISSING_DRIVER &&
                   s.emitters.active.count == 3 && s.emitters.available.count == 1,
               "missing voice driver stops before emitter traversal");
    s.voices.slots[0].key = s.voice_owner.shared_key;
    s.state_2b9c = 91;
    s.auxiliary_state = 7;
    Test_Check(S_StopMasked(&s, 0x1000, NULL) == S_VOICES_OK && s.state_2b9c == 91 &&
                   s.auxiliary_state == 7,
               "masked command preserves command word and auxiliary channel");
    Test_Check(s.emitters.active.count == 1 && s.emitters.active.head == &b->link &&
                   s.emitters.active.tail == &b->link && !b->link.previous && !b->link.next,
               "mask preserves nonmatching middle record independent of key");
    Test_Check(s.emitters.available.count == 3 && s.emitters.available.head == &c->link &&
                   s.emitters.available.tail == &d->link && c->link.next == &a->link &&
                   a->link.previous == &c->link && a->link.next == &d->link &&
                   d->link.previous == &a->link && !c->link.previous && !d->link.next &&
                   a->mask == 0x1000 && d->mask == 0x1001 && a->key == 77,
               "selected emitters append C A D with retained payload and exact links");
    Test_Check(S_StopEmittersMasked(&s.emitters, 0) == 0 && s.emitters.active.count == 1,
               "zero mask is inert");
    Test_Check(S_StopEmittersMasked(&s.emitters, 4) == 1 && !s.emitters.active.count &&
                   s.emitters.available.tail == &b->link,
               "second mask drains last active record");
    Test_Check(S_StopEmittersMasked(&s.emitters, 0xffffffff) == 0 &&
                   s.emitters.available.count == 4,
               "repeat-empty mask cannot duplicate records");
    return 0;
}
