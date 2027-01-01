/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the scenario runner reads of the in game console. It is a unit of its own, so a test of the runner stands in for it. */
#include "game/include/PORT/RUNNER_MATCH.H"
#include "motech/console.h"
#include "motech/engine.h"
#include "sys/sys_engine.h"

int Runner_ConsoleOpen(void)
{
    return motech_console_is_open(motech_engine_console(Sys_Engine()));
}
