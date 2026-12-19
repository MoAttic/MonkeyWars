#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/release_scan.sh with fake yr, gh and Shimmy release seams. They run in well under 100 ms,
# so the test and the fakes use shell builtins and start as few processes as they can.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
SCRIPT="$HERE/release_scan.sh"
NL='
'

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# The fake yr prints a match line for a file whose first line is MALWARE, fails for BROKEN, and writes a YARA-X
# compiler warning on stderr for WARNING while exiting zero with empty stdout.
cat > "$tmp/yr" <<'EOF'
#!/bin/sh
printf '%s\n' "$*" >> "$FAKE_LOG"
read -r c < "$3"
[ "$c" != BROKEN ] || { echo "cannot read" >&2; exit 1; }
[ "$c" != WARNING ] || { echo "warning[non_bool_expr]: non-boolean expression used as boolean" >&2; exit 0; }
[ "$c" != MALWARE ] || echo "Forge_Test $3"
exit 0
EOF
# The fake gh refuses a file whose first line is FORGED.
cat > "$tmp/gh" <<'EOF'
#!/bin/sh
printf '%s\n' "$*" >> "$FAKE_LOG"
read -r c < "$3"
[ "$c" != FORGED ] || { echo "no matching attestation" >&2; exit 1; }
exit 0
EOF
# The fake Shimmy release tool wants the status word of its kind on every file line.
cat > "$tmp/shimmy_release" <<'EOF'
#!/bin/sh
printf '%s\n' "$*" >> "$FAKE_LOG"
word=verified
[ "$2" != yarax ] || word=clean
n=0
while IFS= read -r l; do
    case $l in *"  $word") n=$((n + 1)) ;; esac
done < "$3"
[ "$n" -eq "$(($# - 3))" ]
EOF
chmod 755 "$tmp/yr" "$tmp/gh" "$tmp/shimmy_release"
export FAKE_LOG="$tmp/log"

fail() {
    echo "FAIL: $*" >&2
    exit 1
}

# Reads a file into SLURP. The printed text of a command is checked with case patterns.
slurp() {
    SLURP=""
    while IFS= read -r l; do SLURP="$SLURP$l$NL"; done < "$1"
}

rel="$tmp/rel"
mkdir "$rel"
cd "$rel"
LIN="MonkeyWars-1.0.0-linux-x86_64.run"
WIN="MonkeyWars-1.0.0-windows-x86_64.exe"
printf 'linux installer\n' > "$LIN"
# One sha256sum run digests every content the windows installer takes, so no test step hashes again.
mkdir "$tmp/h"
cd "$tmp/h"
printf 'linux installer\n' > lin
printf 'windows installer\n' > win
printf 'MALWARE\n' > mal
printf 'BROKEN\n' > brk
printf 'FORGED\n' > frg
printf 'WARNING\n' > wrn
for l in $(sha256sum lin win mal brk frg wrn | tr ' ' '_'); do
    case $l in *__lin) H_LIN=${l%%__*} ;; *__win) H_WIN=${l%%__*} ;; *__mal) H_MAL=${l%%__*} ;; *__brk) H_BRK=${l%%__*} ;; *__frg) H_FRG=${l%%__*} ;; *__wrn) H_WRN=${l%%__*} ;; esac
done
cd "$rel"
# Sets the windows installer to the first line $1 and lists the content of that first line in SHA256SUMS.
setwin() {
    printf '%s\n' "$1" > "$WIN"
    case $1 in MALWARE) h=$H_MAL ;; BROKEN) h=$H_BRK ;; FORGED) h=$H_FRG ;; WARNING) h=$H_WRN ;; *) h=$H_WIN ;; esac
    printf '%s  %s\n%s  %s\n' "$H_LIN" "$LIN" "$h" "$WIN" > SHA256SUMS
}
setwin 'windows installer'
printf 'rule x { condition: false }\n' > "$tmp/core.yar"

# 1. A clean scan scans every file with the rules and writes a receipt that covers SHA256SUMS too.
sh "$SCRIPT" scan --release-dir "$rel" --rules "$tmp/core.yar" --receipt "$tmp/yarax.txt" --yr "$tmp/yr"
slurp "$tmp/yarax.txt"
case $SLURP in "Scanner: YARA-X${NL}Ruleset: "*) ;; *) fail "scan header: $SLURP" ;; esac
case $SLURP in *"  $LIN  clean${NL}"*"  $WIN  clean${NL}"*"  SHA256SUMS  clean${NL}Matches: 0${NL}Errors: 0${NL}") ;; *) fail "scan receipt: $SLURP" ;; esac
slurp "$FAKE_LOG"
case $SLURP in "scan $tmp/core.yar $rel/$LIN${NL}scan $tmp/core.yar $rel/$WIN${NL}scan $tmp/core.yar $rel/SHA256SUMS${NL}") ;; *) fail "yr calls: $SLURP" ;; esac

# 1b. Compiler warnings from yr on stderr with empty stdout and zero exit status still produce a clean receipt.
rm -f "$tmp/yarax.txt"
setwin WARNING
sh "$SCRIPT" scan --release-dir "$rel" --rules "$tmp/core.yar" --receipt "$tmp/yarax.txt" --yr "$tmp/yr"
slurp "$tmp/yarax.txt"
case $SLURP in *"  $WIN  clean${NL}"*"  SHA256SUMS  clean${NL}Matches: 0${NL}Errors: 0${NL}") ;; *) fail "warning receipt: $SLURP" ;; esac
setwin 'windows installer'

# 2. A rule match, a scan failure and an empty rules file refuse and leave no receipt.
rm -f "$tmp/yarax.txt"
setwin MALWARE
err=$(sh "$SCRIPT" scan --release-dir "$rel" --rules "$tmp/core.yar" --receipt "$tmp/yarax.txt" --yr "$tmp/yr" 2>&1) && fail "match passed"
case $err in *"matched $WIN"*) ;; *) fail "match: $err" ;; esac
setwin BROKEN
err=$(sh "$SCRIPT" scan --release-dir "$rel" --rules "$tmp/core.yar" --receipt "$tmp/yarax.txt" --yr "$tmp/yr" 2>&1) && fail "error passed"
case $err in *"scan failed for $WIN"*"cannot read"*) ;; *) fail "error: $err" ;; esac
: > "$tmp/empty.yar"
sh "$SCRIPT" scan --release-dir "$rel" --rules "$tmp/empty.yar" --receipt "$tmp/yarax.txt" --yr "$tmp/yr" 2>/dev/null && fail "empty rules passed"
[ ! -e "$tmp/yarax.txt" ] || fail "a refused scan left a receipt"

# 3. An unlisted or changed file refuses before any scan, and the receipt cannot sit in the release directory.
setwin 'windows installer'
: > "$FAKE_LOG"
printf 'extra\n' > notes.txt
sh "$SCRIPT" assets --release-dir "$rel" 2>/dev/null && fail "unlisted file passed"
rm -f notes.txt
printf 'tampered\n' >> "$WIN"
sh "$SCRIPT" scan --release-dir "$rel" --rules "$tmp/core.yar" --receipt "$tmp/yarax.txt" --yr "$tmp/yr" 2>/dev/null && fail "changed file passed"
[ ! -s "$FAKE_LOG" ] || fail "a scan ran on a changed release"
printf 'windows installer\n' > "$WIN"
sh "$SCRIPT" scan --release-dir "$rel" --rules "$tmp/core.yar" --receipt "$rel/yarax.txt" --yr "$tmp/yr" 2>/dev/null && fail "receipt inside the release passed"
rm -f "$rel/yarax.txt.tmp"

# 4. Attestation checks every file with gh, needs a repository and an id, and names a refused file.
sh "$SCRIPT" attest --release-dir "$rel" --receipt "$tmp/attest.txt" --repo owner/name --attestation-id 42 --gh "$tmp/gh"
slurp "$tmp/attest.txt"
case $SLURP in "Provider: GitHub Artifact Attestations${NL}"*"  $LIN  verified${NL}"*"  SHA256SUMS  verified${NL}Attestation: 42${NL}") ;; *) fail "attest receipt: $SLURP" ;; esac
slurp "$FAKE_LOG"
case $SLURP in *"attestation verify $rel/$LIN --repo owner/name${NL}"*) ;; *) fail "gh calls: $SLURP" ;; esac
sh "$SCRIPT" attest --release-dir "$rel" --receipt "$tmp/none.txt" --repo owner/name --attestation-id "" --gh "$tmp/gh" 2>/dev/null && fail "empty id passed"
setwin FORGED
err=$(sh "$SCRIPT" attest --release-dir "$rel" --receipt "$tmp/none.txt" --repo owner/name --attestation-id 42 --gh "$tmp/gh" 2>&1) && fail "forged passed"
case $err in *"did not verify for $WIN"*) ;; *) fail "attest: $err" ;; esac
[ ! -e "$tmp/none.txt" ] || fail "a refused attestation left a receipt"

# 5. Verify hands the receipt and every file, SHA256SUMS included, to the Shimmy release tool.
setwin 'windows installer'
: > "$FAKE_LOG"
sh "$SCRIPT" verify attestation --release-dir "$rel" --receipt "$tmp/attest.txt" --shimmy-release "$tmp/shimmy_release"
slurp "$FAKE_LOG"
case $SLURP in "verify attestation $tmp/attest.txt $rel/$LIN $rel/$WIN $rel/SHA256SUMS${NL}") ;; *) fail "verify call: $SLURP" ;; esac
sh "$SCRIPT" verify other --release-dir "$rel" --receipt "$tmp/attest.txt" --shimmy-release "$tmp/shimmy_release" 2>/dev/null && fail "unknown kind passed"

echo "test_release_scan: ok"
