#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Pin the native controller read to follow port presence, and keep the 1:1 build without it.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SRC="$ROOT/code/game/src/ENGINE/CONTROL/render_controller_input.c"
[ -f "$SRC" ] || { echo "missing $SRC" >&2; exit 1; }

awk '
BEGIN {
    in_native = 0
    saw_follow_in_native = 0
    saw_follow_outside = 0
    saw_rescan_outside = 0
    read_line = 0
    follow_line = 0
    update_line = 0
    in_fn = 0
    fn_body = ""
}
/^#if RAGE_NATIVE_SETTINGS[ \t]*$/ { in_native = 1; next }
/^#endif/ && in_native { in_native = 0; next }
{
    if (in_native) {
        if (index($0, "Control_FollowPortPresence();")) saw_follow_in_native = 1
    } else {
        if (index($0, "Control_FollowPortPresence")) saw_follow_outside = 1
        if (index($0, "n64c_cont_rescan")) saw_rescan_outside = 1
    }
    if (!read_line && index($0, "osContGetReadData(g_controllerPadData);")) read_line = NR
    if (read_line && !follow_line && index($0, "Control_FollowPortPresence();")) follow_line = NR
    if (read_line && !update_line && index($0, "Control_UpdateControllerInput(")) update_line = NR

    if (/^static void Control_FollowPortPresence\(void\) \{/) {
        in_fn = 1
        fn_body = ""
        next
    }
    if (in_fn) {
        if (/^\}/) { in_fn = 0; next }
        fn_body = fn_body "\n" $0
    }
}
END {
    if (!saw_follow_in_native) { print "Control_FollowPortPresence() missing in RAGE_NATIVE_SETTINGS block" > "/dev/stderr"; exit 1 }
    if (saw_follow_outside) { print "Control_FollowPortPresence leaked outside RAGE_NATIVE_SETTINGS" > "/dev/stderr"; exit 1 }
    if (saw_rescan_outside) { print "n64c_cont_rescan leaked outside RAGE_NATIVE_SETTINGS" > "/dev/stderr"; exit 1 }
    if (!(read_line > 0 && read_line < follow_line && follow_line < update_line)) {
        print "ordering mismatch: read=" read_line " follow=" follow_line " update=" update_line > "/dev/stderr"
        exit 1
    }
    if (index(fn_body, "n64c_cont_rescan(0, g_controllerQueryStatus);") == 0) {
        print "missing n64c_cont_rescan(0, g_controllerQueryStatus);" > "/dev/stderr"; exit 1
    }
    norm = fn_body
    gsub(/[ \t\r\n]+/, " ", norm)
    if (index(norm, "s32 mode = g_controllerProfiles[i].mode; Control_RefreshControllerConnection(&g_controllerProfiles[i]); g_controllerProfiles[i].mode = mode;") == 0) {
        print "Control_FollowPortPresence does not preserve profile mode across refresh" > "/dev/stderr"
        exit 1
    }
    print "port presence follow: ok"
}
' "$SRC"
