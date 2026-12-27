#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# capture.sh over stand-in Arcade and TestBench commands: the calls it makes, and that its session is deleted when the
# recording fails, the caller goes away or two run at once. Also the walkthrough. Records and starts nothing.
set -eu
case $0 in */*) CAPTURE=${0%/*}/capture.sh ;; *) CAPTURE=./capture.sh ;; esac
fail() { echo "FAIL: $*" >&2; exit 1; }

fake=$(mktemp -d)
trap 'rm -rf "$fake"' EXIT
mkdir "$fake/bin"
# Each stand-in writes its call into $LOG. REFUSE names the verb it refuses.
cat > "$fake/bin/session" <<'EOF'
#!/bin/sh
echo "session $*" >> "$LOG"
[ "${REFUSE:-}" != "$2" ]
EOF
cat > "$fake/bin/recorder" <<'EOF'
#!/bin/sh
echo "recorder $*" >> "$LOG"
if [ "${REFUSE:-}" = gone ]; then
    # The caller ends capture.sh while the recording runs. The loop is bounded, so a script that keeps it fails.
    trap 'echo "recorder ended" >> "$LOG"; exit 0' TERM
    kill -TERM "$PPID"
    tries=200000
    while [ "$tries" -gt 0 ]; do tries=$((tries - 1)); done
fi
case ${REFUSE:-} in
Recording) exit 1 ;;
nothing) echo '{"Takes":[{"Status":"Unavailable"}]}' ;;
*) echo '{"Takes":[{"Status":"Recorded"}]}' ;;
esac
EOF
chmod 755 "$fake/bin/session" "$fake/bin/recorder"

# captured LOG REFUSE: runs capture.sh and answers its exit status.
captured() {
    LOG=$fake/$1 REFUSE=$2 MW_SESSION_CMD="$fake/bin/session" MW_RECORDER_CMD="$fake/bin/recorder" MW_PERSON=ann MW_ADDRESS=guest.test MW_INTO=/clips MW_SECONDS=8 \
        MW_WIDTH=1920 MW_HEIGHT=1080 MW_RATE=60 MW_SOUND=true sh "$CAPTURE" > "$fake/$1.out" 2> "$fake/$1.err"
}
# session LOG: the session name that the Create of this run gave.
session() { sed -n 's/^session Session Create .*--Subject.Session //p' "$fake/$1"; }
# calls LOG: the calls of one run, one word each.
calls() { sed 's/^\([a-z]* [A-Za-z]*\( [A-Za-z]*\)\{0,1\}\).*/\1/' "$fake/$1" | tr '\n' ,; }

captured good '' &
good=$!
captured twin '' &
twin=$!
captured early Recording &
early=$!
captured gone gone &
gone=$!
captured denied Create &
denied=$!
captured kept Delete &
kept=$!
captured empty nothing &
empty=$!

wait "$good" || fail "a good recording fails: $(cat "$fake/good.err")"
wait "$twin" || fail "a second recording at once fails"
one=$(session good)
two=$(session twin)
[ -n "$one" ] && [ "$one" != "$two" ] || fail "two runs share the session '$one'"
expected="session Session Create --App monkeywars --Person ann --Subject.Person ann --Subject.Session $one
recorder Recording Create --Address guest.test --Hop Compositor --Into /clips --Seconds 8 --Size.Width 1920 \
--Size.Height 1080 --Rate 60 --Sound true --Session.Person ann --Session.Session $one --output=json
session Session Delete --Subject.Person ann --Subject.Session $one"
[ "$(cat "$fake/good")" = "$expected" ] || fail "a recording calls: $(cat "$fake/good")"
[ "$(cat "$fake/good.out")" = '{"Takes":[{"Status":"Recorded"}]}' ] || fail "the answer of TestBench is not shown"
grep -q -x "session Session Delete --Subject.Person ann --Subject.Session $two" "$fake/twin" ||
    fail "the second run does not delete its own session"

every='session Session Create,recorder Recording Create,session Session Delete,'
if wait "$early"; then fail "a refused recording succeeds"; fi
[ "$(calls early)" = "$every" ] || fail "a refused recording leaves: $(calls early)"
status=0; wait "$gone" || status=$?
[ "$status" = 143 ] || fail "a caller that goes away ends with $status"
[ "$(calls gone)" = 'session Session Create,recorder Recording Create,recorder ended,session Session Delete,' ] ||
    fail "a caller that goes away leaves: $(calls gone)"
if wait "$empty"; then fail "a run that recorded nothing succeeds"; fi
[ "$(calls empty)" = "$every" ] || fail "a run that recorded nothing leaves: $(calls empty)"
if wait "$denied"; then fail "a refused session succeeds"; fi
[ "$(calls denied)" = 'session Session Create,session Session Delete,' ] || fail "a refused session calls: $(calls denied)"
if grep -q 'was not deleted' "$fake/denied.err"; then fail "a refused session is reported as left behind"; fi
if wait "$kept"; then fail "a session that stays succeeds"; fi
grep -q 'was not deleted' "$fake/kept.err" || fail "a session that stays is not reported"

# Every setting is required: without one, no call is made.
for name in MW_SESSION_CMD MW_RECORDER_CMD MW_PERSON MW_ADDRESS MW_INTO MW_SECONDS MW_WIDTH MW_HEIGHT MW_RATE \
    MW_SOUND; do
    if (
        export LOG="$fake/unset" MW_SESSION_CMD="$fake/bin/session" MW_RECORDER_CMD="$fake/bin/recorder" \
            MW_PERSON=ann MW_ADDRESS=guest.test MW_INTO=/clips \
            MW_SECONDS=8 MW_WIDTH=1920 MW_HEIGHT=1080 MW_RATE=60 MW_SOUND=true
        unset "$name"
        exec sh "$CAPTURE" 2>/dev/null
    ); then fail "a run without $name starts"; fi
done
[ ! -e "$fake/unset" ] || fail "a run with a missing setting calls: $(cat "$fake/unset")"

# The walkthrough only starts the game: a stand-in prints what it was asked for.
WALK=${CAPTURE%/*}/walkthrough.sh
asked=$(MW_EXE=/bin/echo sh "$WALK" 27 --portable) || fail "the walkthrough does not start the game"
[ "$asked" = "--portable +set g_skipIntro 1 +set g_lightingCycle 1 +demo 2 1 27" ] ||
    fail "the walkthrough asks for another scenario: $asked"
if MW_EXE=/bin/echo sh "$WALK" >/dev/null 2>&1; then fail "a walkthrough without an arena starts"; fi
if MW_EXE=/nonexistent sh "$WALK" 27 >/dev/null 2>&1; then fail "a walkthrough without a game starts"; fi
echo "capture: ok"
