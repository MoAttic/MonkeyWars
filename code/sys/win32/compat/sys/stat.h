/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Windows build: the system header, then the POSIX names the shared sources use (win_posix.h). */
#pragma GCC system_header
#include_next <sys/stat.h>
#include "../win_posix.h"
