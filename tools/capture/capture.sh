#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Records one clip of MonkeyWars in a session of its own. Arcade starts the game as it does for a person, TestBench
# records that session and Arcade ends it. This script starts no game, compositor, sound sink or recorder.
#
# Usage: capture.sh
#
# Environment, all required:
#   MW_SESSION_CMD   the Arcade command, which creates and deletes the session
#   MW_RECORDER_CMD  the TestBench command, which records it
#   MW_PERSON        the person whose Arcade runs the game
#   MW_ADDRESS       the address of that Arcade guest
#   MW_INTO          an existing folder for the clip, on the guest too and writable there by that person
#   MW_SECONDS       the length of the clip
#   MW_WIDTH         its width
#   MW_HEIGHT        its height
#   MW_RATE          its pictures a second
#   MW_SOUND         true records the sound, false does not
#
# Two recordings can run at once. Give each its own MW_INTO.
set -eu

die() { echo "capture: $*" >&2; exit 2; }

[ "$#" -eq 0 ] || die "usage: capture.sh"
for name in MW_SESSION_CMD MW_RECORDER_CMD MW_PERSON MW_ADDRESS MW_INTO MW_SECONDS MW_WIDTH MW_HEIGHT MW_RATE MW_SOUND; do
    eval "[ -n \"\${$name:-}\" ]" || die "$name is not set"
done

# The session is named here, so that it can be ended also after a call that was cut.
session=mw-capture-$(date +%s)-$$
created=0
waited=0
answer=''

finish() {
    status=$?
    trap - EXIT
    trap '' HUP INT TERM
    # $! and not a copy of it: a signal can arrive before a copy is made.
    if [ "$waited" = 0 ] && [ -n "${!:-}" ]; then
        kill -TERM "$!" 2>/dev/null || true
        wait "$!" 2>/dev/null || true
    fi
    [ -z "$answer" ] || rm -f "$answer"
    if ! "$MW_SESSION_CMD" Session Delete --Subject.Person "$MW_PERSON" --Subject.Session "$session"; then
        # A refused Create leaves no session, so only one that was made is reported as left behind.
        if [ "$created" = 1 ]; then
            echo "capture: session $session was not deleted" >&2
            [ "$status" -ne 0 ] || status=1
        fi
    fi
    exit "$status"
}
trap finish EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

"$MW_SESSION_CMD" Session Create --App monkeywars --Person "$MW_PERSON" \
    --Subject.Person "$MW_PERSON" --Subject.Session "$session"
created=1
answer=$(mktemp)

# In the background: a signal to this script ends the wait at once, and the session with it.
"$MW_RECORDER_CMD" Recording Create --Address "$MW_ADDRESS" --Hop Compositor --Into "$MW_INTO" \
    --Seconds "$MW_SECONDS" --Size.Width "$MW_WIDTH" --Size.Height "$MW_HEIGHT" --Rate "$MW_RATE" \
    --Sound "$MW_SOUND" --Session.Person "$MW_PERSON" --Session.Session "$session" --output=json > "$answer" &
status=0
wait "$!" || status=$?
waited=1
cat "$answer"
[ "$status" = 0 ] || exit "$status"
# TestBench also answers success when it recorded nothing: only the take says whether there is a clip.
grep -q '"Status":"Recorded"' "$answer" || { echo "capture: nothing was recorded" >&2; exit 1; }
