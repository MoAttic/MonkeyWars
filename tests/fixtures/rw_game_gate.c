/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Input of cmake/test_rw_game_gate.cmake, compiled with the options of rw_game. GATE_CASE 0 is clean and must compile.
 * Every other case holds one defect that the gate must refuse. No target compiles this file. */

__attribute__((warn_unused_result)) int gate_result(void);
void gate_use(long long value);
void gate_use_pointer(const void *value);
void gate(int *typed, void *untyped, short narrow, int count);

void gate(int *typed, void *untyped, short narrow, int count) {
#if GATE_CASE == 0
    gate_use((long long)(__UINTPTR_TYPE__)typed);
    gate_use((long long)(__UINTPTR_TYPE__)untyped);
    gate_use_pointer((const void *)(__INTPTR_TYPE__)narrow);
    gate_use(gate_result());
#elif GATE_CASE == 1
    gate_use((short)typed);
#elif GATE_CASE == 2
    gate_use((short)untyped);
#elif GATE_CASE == 3
    gate_use_pointer((const char *)narrow);
#elif GATE_CASE == 4
    gate_use_pointer((void *)narrow);
#elif GATE_CASE == 5
    count = count++ + count++;
    gate_use(count);
#elif GATE_CASE == 6
    int *nothing = 0;
    *(int *)0 = count;
    gate_use(*nothing);
#elif GATE_CASE == 7
    gate_result();
#elif GATE_CASE == 8
    gate_use((long)typed); /* 32 bits on Windows x64. */
#elif GATE_CASE == 9
    gate_use((int)typed);
#else
#error "unknown GATE_CASE"
#endif
    (void)typed, (void)untyped, (void)narrow, (void)count;
}
