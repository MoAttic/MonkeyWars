#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/virus_scan.sh with a fake clamscan seam, EICAR fixture and fake VirusTotal curl seam.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
SCRIPT="$HERE/virus_scan.sh"

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# EICAR test string assembled at run time so this source is not a signature hit.
EICAR='X5O!P%@AP[4\PZX54(P^)7CC)7}$'"EICAR-STANDARD-ANTIVIRUS-TEST-FILE!\$H+H*"
VERSION="ClamAV 1.4.1/27480/Fri Dec 13 09:00:00 2026"

mkdir -p "$tmp/bin"
clam="$tmp/bin/clamscan"
cat > "$clam" <<'EOF'
#!/bin/sh
set -eu
printf '%s\n' "$*" >> "$FAKE_CLAM_LOG"
mode="${FAKE_CLAM_MODE:-ok}"
if [ "$#" -eq 1 ] && [ "$1" = "--version" ]; then
    if [ "$mode" = "bad_version" ]; then
        echo "clamscan 1.4.1"
    else
        printf '%s\n' "$FAKE_CLAM_VERSION"
    fi
    exit 0
fi
while [ "$#" -gt 0 ]; do
    [ "$1" = "--" ] && { shift; break; }
    shift
done
found=0
i=0
total=$#
for p in "$@"; do
    i=$((i + 1))
    if [ "$mode" = "skip_last" ] && [ "$i" -eq "$total" ]; then
        continue
    fi
    if [ "$mode" = "unscanned" ]; then
        printf "%s: Can't open file or directory ERROR\n" "$p"
        continue
    fi
    if [ "$mode" = "limits" ] && [ "$i" -eq 1 ]; then
        printf '%s: Heuristics.Limits.Exceeded.MaxFileSize FOUND\n' "$p"
        found=1
        continue
    fi
    if grep -Fq -- "$FAKE_CLAM_EICAR" "$p" 2>/dev/null; then
        printf '%s: Win.Test.EICAR_HDB-1 FOUND\n' "$p"
        found=1
    else
        printf '%s: OK\n' "$p"
    fi
done
if [ "$found" -eq 1 ]; then
    exit 1
fi
[ "$mode" = "exit_two" ] && exit 2
exit 0
EOF
chmod 755 "$clam"

export FAKE_CLAM_LOG="$tmp/clam.log"
export FAKE_CLAM_VERSION="$VERSION"
export FAKE_CLAM_EICAR="$EICAR"
export FAKE_CLAM_MODE="ok"

rel="$tmp/hosted"
receipt="$tmp/clamscan.txt"

reset_release() {
    rm -rf -- "$rel" "$receipt" "$FAKE_CLAM_LOG"
    mkdir -p "$rel"
    printf 'linux installer\n' > "$rel/MonkeyWars-1.0.0-linux-x86_64.run"
    printf 'windows installer\n' > "$rel/MonkeyWars-1.0.0-windows-x86_64.exe"
    printf 'android installer\n' > "$rel/MonkeyWars-1.0.0-android-universal.apk"
    (cd "$rel" && LC_ALL=C sha256sum MonkeyWars-* > SHA256SUMS)
}

# 1. Clean scan writes exact receipt and verify accepts it.
reset_release
out=$(sh "$SCRIPT" scan --release-dir "$rel" --receipt "$receipt" --clamscan "$clam")
[ -f "$receipt" ]
[ "$(head -n1 "$receipt")" = "$VERSION" ]
grep -q -- '--alert-exceeds-max=yes' "$FAKE_CLAM_LOG"
[ "$(wc -l < "$FAKE_CLAM_LOG" | tr -d '[:space:]')" -eq 2 ]
sh "$SCRIPT" verify --release-dir "$rel" --receipt "$receipt"

# 2. EICAR detection refuses and writes no receipt.
reset_release
printf 'MZ%s' "$EICAR" > "$rel/MonkeyWars-1.0.0-windows-x86_64.exe"
(cd "$rel" && LC_ALL=C sha256sum MonkeyWars-* > SHA256SUMS)
rc=0
err=$(sh "$SCRIPT" scan --release-dir "$rel" --receipt "$receipt" --clamscan "$clam" 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -q 'Win.Test.EICAR'
[ ! -e "$receipt" ]

# 3. Non-OK verdicts and exit codes refuse.
for pair in "unscanned:ERROR" "limits:Heuristics.Limits.Exceeded" "skip_last:no verdict for" "exit_two:clamscan exited 2" "bad_version:ClamAV line"; do
    mode=${pair%%:*}
    needle=${pair#*:}
    reset_release
    rc=0
    err=$(FAKE_CLAM_MODE="$mode" sh "$SCRIPT" scan --release-dir "$rel" --receipt "$receipt" --clamscan "$clam" 2>&1) || rc=$?
    [ "$rc" -ne 0 ] || { echo "FAIL: mode $mode unexpectedly passed" >&2; exit 1; }
    printf '%s\n' "$err" | grep -Fq "$needle" || { echo "FAIL: mode $mode missing $needle in: $err" >&2; exit 1; }
    [ ! -e "$receipt" ]
done

# 4. Missing clamscan refuses.
reset_release
rc=0
err=$(sh "$SCRIPT" scan --release-dir "$rel" --receipt "$receipt" --clamscan "$tmp/bin/absent" 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -q 'cannot run'

# 5. Receipt inside release dir refuses.
reset_release
rc=0
err=$(sh "$SCRIPT" scan --release-dir "$rel" --receipt "$rel/clamscan.txt" --clamscan "$clam" 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -q 'outside the release directory'

# 6. Missing, unlisted, symlink, or tampered asset refuses before clamscan.
reset_release
rm -f -- "$rel/MonkeyWars-1.0.0-linux-x86_64.run"
! sh "$SCRIPT" scan --release-dir "$rel" --receipt "$receipt" --clamscan "$clam" 2>/dev/null
[ ! -e "$FAKE_CLAM_LOG" ]

reset_release
printf 'extra\n' > "$rel/notes.txt"
! sh "$SCRIPT" scan --release-dir "$rel" --receipt "$receipt" --clamscan "$clam" 2>/dev/null
[ ! -e "$FAKE_CLAM_LOG" ]

reset_release
printf 'tampered\n' >> "$rel/MonkeyWars-1.0.0-linux-x86_64.run"
! sh "$SCRIPT" scan --release-dir "$rel" --receipt "$receipt" --clamscan "$clam" 2>/dev/null
[ ! -e "$FAKE_CLAM_LOG" ]

# 7. Verify catches tampered receipt (missing line, bad sha, bad verdict, extra asset).
reset_release
sh "$SCRIPT" scan --release-dir "$rel" --receipt "$receipt" --clamscan "$clam" >/dev/null
sed '$d' "$receipt" > "$tmp/short.txt"
! sh "$SCRIPT" verify --release-dir "$rel" --receipt "$tmp/short.txt" 2>/dev/null
sed 's/  OK$/  FOUND/' "$receipt" > "$tmp/badverdict.txt"
! sh "$SCRIPT" verify --release-dir "$rel" --receipt "$tmp/badverdict.txt" 2>/dev/null
printf '0000000000000000000000000000000000000000000000000000000000000000  ghost.bin  OK\n' >> "$receipt"
! sh "$SCRIPT" verify --release-dir "$rel" --receipt "$receipt" 2>/dev/null

# 8. VirusTotal lookup + upload + flagged refusal via fake curl seam.
fake_curl="$tmp/bin/fake-curl"
cat > "$fake_curl" <<'EOF'
#!/bin/sh
set -eu
out=""
method="GET"
url=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        -o) out=$2; shift 2 ;;
        -X) method=$2; shift 2 ;;
        -H|-w|-F) shift 2 ;;
        -sS) shift ;;
        *) url=$1; shift ;;
    esac
done
mode="${FAKE_VT_MODE:-known_clean}"
if [ "$method" = "GET" ]; then
    case "$mode" in
        known_clean)
            echo '{"data":{"attributes":{"last_analysis_stats":{"malicious":0,"suspicious":0}}}}' > "$out"
            printf '200'
            ;;
        flagged)
            echo '{"data":{"attributes":{"last_analysis_stats":{"malicious":1,"suspicious":0}}}}' > "$out"
            printf '200'
            ;;
        unknown_upload)
            echo '{}' > "$out"
            printf '404'
            ;;
    esac
else
    echo '{"data":{"id":"analysis-1"}}' > "$out"
    printf '200'
fi
EOF
chmod 755 "$fake_curl"

reset_release
vt_out=$(CI_VIRUSTOTAL_CURL="$fake_curl" VIRUSTOTAL_API_KEY="test-key" FAKE_VT_MODE="known_clean" \
    sh "$SCRIPT" virustotal --release-dir "$rel")
[ "$(printf '%s\n' "$vt_out" | wc -l | tr -d '[:space:]')" -eq 3 ]
printf '%s\n' "$vt_out" | grep -q 'https://www.virustotal.com/gui/file/'

vt_up=$(CI_VIRUSTOTAL_CURL="$fake_curl" VIRUSTOTAL_API_KEY="test-key" FAKE_VT_MODE="unknown_upload" \
    sh "$SCRIPT" virustotal --release-dir "$rel")
[ "$(printf '%s\n' "$vt_up" | wc -l | tr -d '[:space:]')" -eq 3 ]

rc=0
err=$(CI_VIRUSTOTAL_CURL="$fake_curl" VIRUSTOTAL_API_KEY="test-key" FAKE_VT_MODE="flagged" \
    sh "$SCRIPT" virustotal --release-dir "$rel" 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -q 'flag'

echo "test_virus_scan: ok"
