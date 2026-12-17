#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Contract: no data-image byte storage that the us-rev1 build reads as a wider
# word holds bytes whose native read differs (tools/mixed_storage_reads.sh exits 0).
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
MSR="$ROOT/tools/mixed_storage_reads.sh"
GAME="$ROOT/code/game"

# 1. Real tree must be clean for us-rev1.
out=$(sh "$MSR" --version us-rev1 --game "$GAME")
printf '%s\n' "$out" | grep -Fq '0 wide read(s) of byte storage' || {
    echo "real tree not clean: $out" >&2; exit 1
}

# 2. Record slice: g_frameHeapFreeByteStats + 4 == 0x800D2BE0 and TSMOS_REQUESTFRONTENDSHUTDOWN_DATA.c uses w1[9].
grep -Eq '^[[:space:]]*g_frameHeapFreeByteStats[[:space:]]*=[[:space:]]*0x800[dD]2[bB][dD][cC];' \
    "$GAME/versions/us-rev1/symbol_addrs.txt" "$GAME/versions/us-rev1/aliases.txt" || {
    echo "g_frameHeapFreeByteStats pin mismatch" >&2; exit 1
}
UNIT="$GAME/src/DATA/COMMON/COMMON/TSMOS_REQUESTFRONTENDSHUTDOWN_DATA.c"
grep -Fq 'unsigned int w1[9];' "$UNIT" || { echo "missing unsigned int w1[9] in $UNIT" >&2; exit 1; }
grep -Fq '0x4CBEBC20, 0xCCBEBC20, 0x00000000' "$UNIT" || { echo "missing 0x4CBEBC20 words in $UNIT" >&2; exit 1; }

# 3. Synthetic fixture: zero_word (palindrome) ignored, de_word (#if VERSION_DE) ignored, real_word flagged.
TMP=$(mktemp -d "${TMPDIR:-/tmp}/test-msr.XXXXXX")
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/versions/us-rev1" "$TMP/include" "$TMP/src/DATA"
cat > "$TMP/versions/us-rev1/symbol_addrs.txt" <<'EOF'
blob = 0x80001000;
zero_word = 0x80001000;
real_word = 0x80001004;
de_word = 0x80001008;
EOF
cat > "$TMP/include/X.H" <<'EOF'
extern u32 zero_word;
extern u32 real_word;
#if defined(VERSION_DE)
extern u32 de_word;
#endif
EOF
cat > "$TMP/src/DATA/X.c" <<'EOF'
unsigned char blob[12] = {
    0, 0, 0, 0, 0x4C, 0xBE, 0xBC, 0x20, 1, 2, 3, 4,
};
EOF

set +e
syn=$(sh "$MSR" --version us-rev1 --game "$TMP")
rc=$?
set -e
[ "$rc" -eq 1 ] || { echo "synthetic fixture should have exited 1, got $rc: $syn" >&2; exit 1; }
printf '%s\n' "$syn" | grep -Fq 'real_word' || { echo "synthetic fixture missed real_word: $syn" >&2; exit 1; }
if printf '%s\n' "$syn" | grep -Eq 'zero_word|de_word'; then
    echo "synthetic fixture falsely flagged zero_word or de_word: $syn" >&2
    exit 1
fi
printf '%s\n' "$syn" | grep -Fq '1 wide read(s) of byte storage' || {
    echo "synthetic fixture count mismatch: $syn" >&2; exit 1
}

echo "mixed storage reads: ok"
