#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Exercise native prepare.c: depfile repair, error handling, active branches, stop exit 78, stable paths, varargs.
set -eu

[ "$#" -ge 3 ] || { echo "usage: test_prepare.sh PREPARE_BIN COMPILER WORK_DIR [--m32]" >&2; exit 2; }
PREPARE=$1
CC=$2
WORK=$3
ARCH=""
if [ "${4:-}" = "--m32" ]; then ARCH="-m32"; fi

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
SHIM_DIR=$(CDPATH= cd -- "$ROOT/.." && pwd -P)
mkdir -p "$WORK"
tmp=$(mktemp -d "$WORK/prep.XXXXXX")
trap 'rm -rf -- "$tmp"' EXIT

# 1. Failed header records dependency and recovers when fixed.
mkdir -p "$tmp/t1"
printf 'struct Record { int team; int team; };\n' > "$tmp/t1/shared.h"
printf '#include "shared.h"\nint actual(void) { return 7; }\n' > "$tmp/t1/unit.c"
if "$PREPARE" --compiler "$CC" --source "$tmp/t1/unit.c" \
    --output "$tmp/t1/unit.i" --stubs "$tmp/t1/unit.stubs.c" \
    --inventory "$tmp/t1/unit.json" --depfile "$tmp/t1/unit.d" \
    -- -std=gnu89 $ARCH -DNON_MATCHING 2>/dev/null; then
    echo "FAIL: broken header unexpectedly succeeded" >&2
    exit 1
fi
grep -Fq "$tmp/t1/shared.h" "$tmp/t1/unit.d"
[ ! -e "$tmp/t1/unit.i" ]
printf 'struct Record { int characterId; int team; };\n' > "$tmp/t1/shared.h"
"$PREPARE" --compiler "$CC" --source "$tmp/t1/unit.c" \
    --output "$tmp/t1/unit.i" --stubs "$tmp/t1/unit.stubs.c" \
    --inventory "$tmp/t1/unit.json" --depfile "$tmp/t1/unit.d" \
    -- -std=gnu89 $ARCH -DNON_MATCHING
grep -Fq "characterId" "$tmp/t1/unit.i"

# 2. Active branches, INCLUDE_ASM missing stop exits 78 with boot-missing: absent.
mkdir -p "$tmp/t2"
cat > "$tmp/t2/source.c" <<'EOF'
const char quote = '"';
#if defined(VERSION_US_REV1)
extern long absent(int, double);
INCLUDE_ASM("text", absent);
#else
INCLUDE_ASM("text", wrong_version);
#endif
#ifdef NON_MATCHING
int actual(void) { return 23; }
#else
INCLUDE_ASM("text", actual);
#endif
const char *literal = "extern void n64c_missing_marker_fake(void);";
EOF
"$PREPARE" --compiler "$CC" --source "$tmp/t2/source.c" \
    --output "$tmp/t2/source.i" --stubs "$tmp/t2/stubs.c" \
    --inventory "$tmp/t2/inventory.json" --depfile "$tmp/t2/source.d" \
    -- -std=gnu89 $ARCH -DNON_MATCHING -DVERSION_US_REV1 -include "$ROOT/native.h"
[ "$(jq -r '.missing | join(",")' "$tmp/t2/inventory.json")" = "absent" ]
cat > "$tmp/t2/main.c" <<'EOF'
extern int actual(void);
extern long absent(int, double);
int main(int argc, char **argv) {
    (void)argv;
    if (actual() != 23) return 91;
    if (argc > 1) absent(7, 2.5);
    return 0;
}
EOF
"$CC" -std=gnu89 $ARCH -I"$SHIM_DIR" -DRAGE_DEBUG_SWITCHES=1 \
    "$tmp/t2/source.i" "$tmp/t2/stubs.c" \
    "$SHIM_DIR/../code/debug/native_debug_switches.c" "$SHIM_DIR/../code/debug/native_probe.c" \
    "$ROOT/missing.c" "$tmp/t2/main.c" -o "$tmp/t2/check"
"$tmp/t2/check"
rc=0
err=$("$tmp/t2/check" stop 2>&1) || rc=$?
[ "$rc" -eq 78 ]
[ "$err" = "boot-missing: absent" ]

# 3. Data markers stay unresolved.
mkdir -p "$tmp/t3"
cat > "$tmp/t3/data.c" <<'EOF'
INCLUDE_DATA("data", table);
INCLUDE_RODATA("rodata", names);
INCLUDE_BSS("bss", state, 64);
extern int table[];
int read_table(void) { return table[0]; }
EOF
"$PREPARE" --compiler "$CC" --source "$tmp/t3/data.c" \
    --output "$tmp/t3/data.i" --stubs "$tmp/t3/stubs.c" \
    --inventory "$tmp/t3/inv.json" --depfile "$tmp/t3/data.d" \
    -- -std=gnu89 $ARCH -DNON_MATCHING -DVERSION_US_REV1 -include "$ROOT/native.h"
[ "$(jq -r '.data | sort | join(",")' "$tmp/t3/inv.json")" = "names,state,table" ]
[ "$(jq -r '.missing | length' "$tmp/t3/inv.json")" -eq 0 ]

# 4. Path mapping is stable across separate trees.
for tree in a b; do
    mkdir -p "$tmp/t4/$tree/include"
    printf '#define VALUE 5\n' > "$tmp/t4/$tree/include/h.h"
    printf '#include "h.h"\nint value(void) { return VALUE; }\nconst char *f = __FILE__;\n' > "$tmp/t4/$tree/u.c"
    "$PREPARE" --compiler "$CC" --source "$tmp/t4/$tree/u.c" \
        --output "$tmp/t4/$tree/u.i" --stubs "$tmp/t4/$tree/u.stubs.c" \
        --inventory "$tmp/t4/$tree/u.json" --depfile "$tmp/t4/$tree/u.d" \
        --map "$tmp/t4/$tree=tree" \
        -- -std=gnu89 $ARCH -I"$tmp/t4/$tree/include"
done
cmp -s "$tmp/t4/a/u.i" "$tmp/t4/b/u.i"
grep -Fq '"tree/u.c"' "$tmp/t4/b/u.i"
! grep -Fq "$tmp/t4/a" "$tmp/t4/a/u.i"

# 5. Native varargs compile and execute cleanly.
mkdir -p "$tmp/t5"
cat > "$tmp/t5/va.c" <<'EOF'
#include <stdarg.h>
double sum(int count, ...) {
    va_list ap;
    double value;
    va_start(ap, count);
    value = va_arg(ap, double);
    value += va_arg(ap, int);
    va_end(ap);
    return value;
}
EOF
"$PREPARE" --compiler "$CC" --source "$tmp/t5/va.c" \
    --output "$tmp/t5/va.i" --stubs "$tmp/t5/stubs.c" \
    --inventory "$tmp/t5/inv.json" --depfile "$tmp/t5/va.d" \
    -- -std=gnu89 $ARCH -DNON_MATCHING -DVERSION_US_REV1 -include "$ROOT/native.h"
printf 'extern double sum(int count, ...);\nint main(void) { return sum(2, 3.25, 7) != 10.25; }\n' > "$tmp/t5/main.c"
"$CC" -std=gnu89 $ARCH -I"$SHIM_DIR" -DRAGE_DEBUG_SWITCHES=1 \
    "$tmp/t5/va.i" "$tmp/t5/stubs.c" \
    "$SHIM_DIR/../code/debug/native_debug_switches.c" "$SHIM_DIR/../code/debug/native_probe.c" \
    "$ROOT/missing.c" "$tmp/t5/main.c" -o "$tmp/t5/check"
"$tmp/t5/check"

echo "test_prepare: ok"
