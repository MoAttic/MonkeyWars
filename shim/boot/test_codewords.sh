#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Test shim/boot/codewords.c against synthetic 32-bit and 64-bit images.
set -eu

[ "$#" -eq 1 ] || { echo "usage: test_codewords.sh CODEWORDS_BIN" >&2; exit 2; }
BIN=$1

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

cat > "$tmp/image.c" <<'EOF'
/* Generated original data image */
#ifdef __ANDROID__
__asm__(
    ".incbin \"x/image.bin\", 0, 4\n"
);
#else
__asm__(
    ".section .rodata.native_boot_image,\"a\"\n"
    ".incbin \"x/image.bin\", 0, 4\n"
    ".long Action_ClearBreakableState\n"
    ".incbin \"x/image.bin\", 8, 8\n"
    ".long Turret_Setup\n"
    ".long Turret_Code_IDLE_Address\n"
    ".previous\n"
);
#endif
const NativeBootImage native_boot_image[] = {
    {847076u, 0u, 24u},
};
const NativeBootRomImage n64c_boot_rom_image[] = {
    {0x1bd2a0u, 0u, 4u},
};
EOF

# 24 bytes: [0..3]=0, [4..7]=0, [8..11]=0x002045CC LE, [12..15]=0, [16..23]=0
printf '\000\000\000\000\000\000\000\000\314\105\040\000\000\000\000\000\000\000\000\000\000\000\000\000' > "$tmp/image.bin"

# 1. Valid relocation passes.
printf 'rom\taddress\tword\ttarget\tcontainer\n0xcf8e8\t0x800cece8\t0x002045cc\tAction_ClearBreakableState\tg_test\n' > "$tmp/ok.tsv"
"$BIN" check --table "$tmp/ok.tsv" --image "$tmp" >/dev/null

# 2. Raw, zero, unplaced, and wrong relocations each fail by state name.
cat > "$tmp/bad.tsv" <<'EOF'
rom	address	word	target	container
0xcf8ec	0x800cecec	0x002045cc	Action_ClearBreakableState	g_test
0xcf8f0	0x800cecf0	0x00203ad8	Turret_Code_IDLE	g_test
0xcf924	0x800ced24	0x00203ad8	Turret_Code_IDLE	g_test
0xcf8f4	0x800cecf4	0x00203ad8	Turret_Code_IDLE	g_test
EOF
rc=0
out=$("$BIN" check --table "$tmp/bad.tsv" --image "$tmp") || rc=$?
[ "$rc" -eq 1 ]
printf '%s\n' "$out" | grep -q 'codewords: raw '
printf '%s\n' "$out" | grep -q 'codewords: zero '
printf '%s\n' "$out" | grep -q 'codewords: unplaced '
printf '%s\n' "$out" | grep -q 'codewords: wrong '

# 3. Alias pinned at function address passes when --source is given.
mkdir -p "$tmp/src/versions/us-rev1"
cat > "$tmp/src/versions/us-rev1/symbol_addrs.txt" <<'EOF'
Turret_Code_IDLE = 0x80203ad8; // type:func
Turret_Code_IDLE_Address = 0x00203ad8; //
EOF
printf 'rom\taddress\tword\ttarget\tcontainer\n0xcf8f8\t0x800cecf8\t0x00203ad8\tTurret_Code_IDLE\tg_test\n' > "$tmp/alias.tsv"
! "$BIN" check --table "$tmp/alias.tsv" --image "$tmp" >/dev/null
"$BIN" check --table "$tmp/alias.tsv" --image "$tmp" --source "$tmp/src" >/dev/null

# 4. Retired container requires absence.
printf 'rom\taddress\tword\ttarget\tcontainer\n0xcf8e8\t0x800cece8\t0x002045cc\tAction_ClearBreakableState\tg_test\n0xcf924\t0x800ced24\t0x00203ad8\tTurret_Code_IDLE\tg_test\n' > "$tmp/abs.tsv"
rc=0
out=$("$BIN" check --table "$tmp/abs.tsv" --image "$tmp" --absent-container g_test) || rc=$?
[ "$rc" -eq 1 ]
printf '%s\n' "$out" | grep -q 'unexpectedly-placed'

# 5. Exemptions pass with reason, fail when stale, exit 2 without reason.
printf 'rom\taddress\tword\ttarget\tcontainer\n0xcf8ec\t0x800cecec\t0x002045cc\tAction_ClearBreakableState\tg_test\n' > "$tmp/ex_tbl.tsv"
printf '0xcf8ec\tjump table not read natively\n' > "$tmp/ex.tsv"
"$BIN" check --table "$tmp/ex_tbl.tsv" --image "$tmp" --exempt "$tmp/ex.tsv" >/dev/null
printf '0xcf8ec\tjump table\n0x1234\tgone\n' > "$tmp/ex.tsv"
rc=0
"$BIN" check --table "$tmp/ex_tbl.tsv" --image "$tmp" --exempt "$tmp/ex.tsv" >/dev/null || rc=$?
[ "$rc" -eq 1 ]
printf '0xcf8ec\t  \n' > "$tmp/ex.tsv"
rc=0
"$BIN" check --table "$tmp/ex_tbl.tsv" --image "$tmp" --exempt "$tmp/ex.tsv" >/dev/null || rc=$?
[ "$rc" -eq 2 ]

echo "test_codewords: ok"
