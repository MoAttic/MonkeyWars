/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fault record of the debug flavour (n64c_debug.h): N64C_FAULT_FRAME names the file a supervisor reads the registers, stack
 * and frames of a host fault from. Linked only when RAGE_DEBUG_SWITCHES is on, in place of os_fault_frame_off.c. */
#include "../../code/debug/native_debug_switches.h"
#include "../core/n64c_memory.h"
#include "n64c_host.h"

#if defined(__linux__)
#include <fcntl.h>
#include <signal.h>
#include <sys/syscall.h>
#include <unistd.h>

void n64c_fault_frame_record(const void *info, const void *context)
{
    const char *path = n64c_debug_env(N64cDebugFaultFrame);
    char text[2048];
    const int length = path ? n64c_memory_fault_json(text, sizeof text, SIGSEGV, info, context, (int)syscall(SYS_gettid)) : 0;
    const int fd = length > 0 ? open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644) : -1;
    if (fd < 0) return;
    if (write(fd, text, (size_t)length) < 0) {}
    (void)close(fd);
}
#elif defined(_WIN32)
#include <windows.h>

void n64c_fault_frame_record(const void *info, const void *context)
{
    const char *path = n64c_debug_env(N64cDebugFaultFrame);
    char text[2048];
    const int length = path ? n64c_memory_fault_json(text, sizeof text, 11, info, context, (int)GetCurrentThreadId()) : 0;
    HANDLE file = length > 0 ? CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)
                             : INVALID_HANDLE_VALUE;
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(file, text, (DWORD)length, &written, NULL);
    CloseHandle(file);
}
#endif
