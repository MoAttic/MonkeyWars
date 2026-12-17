/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_cpu_budget.h"

int Sys_ApplyCpuBudgetHints(ShimmyCpuBudget *out_budget) {
    ShimmyCpuBudget budget;
    shimmy_runtime_probe_cpu_budget(&budget);
    if (out_budget)
        *out_budget = budget;
    return shimmy_runtime_apply_low_end_env_hints(&budget);
}

int Sys_ApplyCpuBudgetHintsWith(const ShimmyCpuBudget *budget,
                                ShimmyRuntimeEnvGetFn get_fn,
                                ShimmyRuntimeEnvSetFn set_fn,
                                void *userdata) {
    return shimmy_runtime_apply_low_end_env_hints_with(budget, get_fn, set_fn, userdata);
}
