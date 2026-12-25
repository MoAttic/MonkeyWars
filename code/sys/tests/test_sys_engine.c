/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The engine binding (sys_engine.c) over a wrapped host lookup: nothing before a bind and after an unbind. */
#include "sys/sys_engine.h"
#include "test_check.h"

static int engine_marker, host_marker;
static const MoTechEngine *asked;

/* The wrapped motech_engine_host: records the engine it was asked about. */
const MoTechHost *fake_engine_host(const MoTechEngine *engine) __asm__("__wrap_motech_engine_host");
const MoTechHost *fake_engine_host(const MoTechEngine *engine) {
    asked = engine;
    return (const MoTechHost *)&host_marker;
}

int main(void) {
    Test_Check(Sys_Engine() == NULL && Sys_Host() == NULL && asked == NULL, "nothing is bound at the start");
    MoTechEngine *engine = (MoTechEngine *)&engine_marker;
    Sys_EngineBind(engine);
    Test_Check(Sys_Engine() == engine, "the bound engine is answered");
    Test_Check(Sys_Host() == (const MoTechHost *)&host_marker && asked == engine, "its host table is answered");
    asked = NULL;
    Sys_EngineBind(NULL);
    Test_Check(Sys_Engine() == NULL && Sys_Host() == NULL && asked == NULL, "a withdrawn engine is not asked");
    return 0;
}
