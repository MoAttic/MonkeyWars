/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_CPU_BUDGET_H
#define SYS_CPU_BUDGET_H
/* Portable CPU and worker thread budget startup helper backed by Shimmy's runtime.
 * Applies conservative thread-pool hints (such as LP_NUM_THREADS and MESA_GLTHREAD) when unset
 * on low-end or constrained environments across Linux, Windows, and Android before GL/Mesa/SDL init. */

#include "shimmy/runtime/cpu_budget.h"

/* Probes the current process CPU budget via Shimmy and applies conservative thread-pool env hints
 * on low-end or constrained hardware without overwriting caller-set variables.
 * Writes the probed budget to out_budget when non-NULL. Returns the number of hints set. */
int Sys_ApplyCpuBudgetHints(ShimmyCpuBudget *out_budget);

/* Testable seam using caller-supplied budget and environment hooks. */
int Sys_ApplyCpuBudgetHintsWith(const ShimmyCpuBudget *budget,
                                ShimmyRuntimeEnvGetFn get_fn,
                                ShimmyRuntimeEnvSetFn set_fn,
                                void *userdata);

#endif /* SYS_CPU_BUDGET_H */
