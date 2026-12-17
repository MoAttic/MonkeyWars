/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/n64/memory_config.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

/* Only the platform file/log seams are mocked; registration, commands and archive are real. */
static const char *saved_config;
void Sys_Log(const char *message) {
    (void)message;
}
void Sys_Free(void *memory) {
    free(memory);
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    *size = 0;
    if (!saved_config || strcmp(path, "user/" COM_CONFIG))
        return NULL;
    *size = strlen(saved_config);
    Test_Check(*size <= maximum, "bounded config read");
    char *copy = malloc(*size + 1);
    Test_Check(copy != NULL, "config allocation");
    memcpy(copy, saved_config, *size + 1);
    return copy;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    (void)path;
    (void)buffer;
    (void)size;
    return false;
}
int main(void) {
    Com_Context common;
    Test_Check(Com_Init(&common, "user", "user"), "common startup");
    const Com_Cvar *pak = Com_CvarFind(&common.cvars, "com_expansionPak");
    Test_Check(pak && !strcmp(pak->value, "1") && (pak->flags & COM_CVAR_ARCHIVE),
               "Expansion Pak defaults on and is archived");
    Test_Check(N64_RdramBytes(&common.cvars) == UINT32_C(0x800000),
               "default maps to 8 MiB osMemSize");
    saved_config = "seta com_expansionPak \"0\"\n";
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(!common.commands.length && N64_RdramBytes(&common.cvars) == UINT32_C(0x400000),
               "archived config maps off to 4 MiB osMemSize before boot");
    char archive[1024];
    Test_Check(Com_CvarWriteArchive(&common.cvars, archive, sizeof(archive)) > 0 &&
                   strstr(archive, saved_config),
               "off setting survives writeconfig serialization");
    Com_Shutdown(&common);
    saved_config = archive;
    Test_Check(Com_Init(&common, "user", "user"), "second startup");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(N64_RdramBytes(&common.cvars) == UINT32_C(0x400000),
               "archived off setting survives restart");
    Test_Check(Com_CommandAppend(&common.commands, "set com_expansionPak 1"), "runtime command");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(N64_RdramBytes(&common.cvars) == UINT32_C(0x800000),
               "on maps back to 8 MiB osMemSize");
    Com_Shutdown(&common);
    return 0;
}
