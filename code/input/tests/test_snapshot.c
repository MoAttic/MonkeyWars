/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "client/in_snapshot.h"
#include "../test_check.h"
int main(void) {
    In_Snapshot s = {7, 9, 0};
    In_TickSnapshot(&s);
    Test_Check(s.mode == 7 && s.active == 9 && s.remaining_updates == 0,
               "zero countdown preserves active state");
    s.remaining_updates = 2;
    In_TickSnapshot(&s);
    Test_Check(s.active == 9 && s.remaining_updates == 1, "nonfinal update retains active state");
    In_TickSnapshot(&s);
    Test_Check(s.mode == 7 && s.active == 0 && s.remaining_updates == 0,
               "expiry clears only active and countdown");
    s = (In_Snapshot){3, 1, UINT32_MAX};
    In_TickSnapshot(&s);
    Test_Check(s.mode == 3 && s.active == 1 && s.remaining_updates == UINT32_MAX - 1,
               "negative original word decrements without signed C overflow");
    return 0;
}
