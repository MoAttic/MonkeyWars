/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <string.h>

void Sys_Log(const char *message) {
    (void)message;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    (void)path;
    (void)maximum;
    *size = 0;
    return NULL;
}
int main(void) {
    Com_Filesystem files;
    char path[128];
    Test_Check(Com_FSInit(&files, "data") &&
                   Com_FSPath(&files, "textures/test.bin", path, sizeof(path)) &&
                   strcmp(path, "data/textures/test.bin") == 0,
               "relative data path");
    const char *invalid[] = {"",     "/etc/file", "../file", "a/../b", "./file",
                             "a//b", "a/",        "C:file",  "a\\b"};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
        Test_Check(!Com_FSPath(&files, invalid[i], path, sizeof(path)),
                   "reject path escape or ambiguous component");
    Test_Check(!Com_FSPath(&files, "file", path, 4), "path truncation rejected");
    Test_Check(!Com_FSInit(&files, ""), "empty data root rejected");
    return 0;
}
