#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build and run an instrumented fixture through the native trace table generator and hit census.
set -eu

[ "$#" -ge 3 ] || { echo "usage: test_trace.sh BUILDER_BIN COMPILER WORK_DIR [--m32]" >&2; exit 2; }
BUILDER=$1
CC=$2
WORK=$3
ARCH=""
if [ "${4:-}" = "--m32" ]; then ARCH="-m32"; fi

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
SHIM_DIR=$(CDPATH= cd -- "$ROOT/.." && pwd -P)
mkdir -p "$WORK"
tmp=$(mktemp -d "$WORK/trace.XXXXXX")
trap 'rm -rf -- "$tmp"' EXIT

mkdir -p "$tmp/source/versions/test" "$tmp/out"
cat > "$tmp/source/versions/test/symbol_addrs.txt" <<'EOF'
alpha = 0x80000010; // type:func
beta = 0x80000020; // type:func
D_data = 0x80000030; //
shimmed = 0x80000050; // type:func
native_api = 0x80000080; // type:func
osLib = 0x802B0000; // type:func
osNative = 0x802B0010; // type:func
EOF

cat > "$tmp/trace.tsv" <<'EOF'
order	address	symbol	decomp_name
1	0x80000010	alpha
2	0x80000020	beta_old	beta
3	0x80000030	gamma_fn
4	0x80000040	delta
5	0x80000050	shimmed
6	0x80000060	not_linked
7	0x80000070	host_shim
8	0x80000080	native_api
EOF

cat > "$tmp/input.json" <<'EOF'
{
  "version": "test",
  "sources": [],
  "bindings": {
    "shimmed": "host_shim",
    "shimmed_alias": "host_shim",
    "dead_bound": "never_shim",
    "game_alias": "alpha"
  },
  "stops": {}
}
EOF

cat > "$tmp/sched_glue.c" <<'EOF'
void host_shim(void) {}
void native_api(void) {}
void never_shim(void) {}
void osNative(void) {}
EOF

# 1. Valid trace table generation checks.
"$BUILDER" trace "$tmp/trace.tsv" "$tmp/input.json" "$tmp/source" "$tmp/out" "$tmp/sched_glue.c"
table="$tmp/out/trace_table.c"
grep -Fq '{2, 0x80000020u, 0, {"beta_old", "beta"}}' "$table"
grep -Fq '{5, 0x80000050u, 1, {"shimmed"}}' "$table"
grep -Fq 'native_trace_count = 8;' "$table"
host_line=$(grep -F '{"host_shim",' "$table")
printf '%s\n' "$host_line" | grep -Fq 'host_shim'
printf '%s\n' "$host_line" | grep -Fq 'shimmed'
printf '%s\n' "$host_line" | grep -Fq 'shimmed_alias'
grep -Fq 'native_shim_count = 3;' "$table"
grep -Fq 'native_trace_function_count = 1;' "$table"
! grep -Fq '"game_alias"' "$table"

# 2. Malformed trace TSV is refused.
printf 'order\taddress\tsymbol\n2\t0x80000010\talpha\n' > "$tmp/bad.tsv"
if "$BUILDER" trace "$tmp/bad.tsv" "$tmp/input.json" "$tmp/source" "$tmp/out_bad" "$tmp/sched_glue.c" 2>/dev/null; then
    echo "FAIL: bad trace order accepted" >&2
    exit 1
fi

# 3. Compile instrumented fixture and verify hit census runs cleanly.
cat > "$tmp/game.c" <<'EOF'
extern void native_trace_event(const char *) __attribute__((weak));
void alpha(void) {}
void beta(void) { alpha(); }
void gamma_fn(void) {}
void delta(void) {}
void shimmed(void) {}
void host_shim(void) {}
void native_api(void) {}
void never_shim(void) {}
volatile int take_shim;
int real_main(void) {
    native_trace_event("first thread start");
    host_shim();
    host_shim();
    native_api();
    if (take_shim) never_shim();
    beta();
    beta();
    delta();
    return 0;
}
EOF

cat > "$tmp/driver.c" <<'EOF'
extern void native_trace_init(void);
extern void native_trace_summary(void);
extern int real_main(void);
int main(void) {
    native_trace_init();
    int r = real_main();
    native_trace_summary();
    return r;
}
EOF

"$CC" $ARCH -finstrument-functions -I"$ROOT" -I"$SHIM_DIR" -c "$tmp/game.c" -o "$tmp/game.o"
"$CC" $ARCH -I"$ROOT" -I"$SHIM_DIR" -c "$ROOT/trace.c" -o "$tmp/trace.o"
"$CC" $ARCH -DRAGE_DEBUG_SWITCHES=1 -I"$ROOT" -I"$SHIM_DIR" -c "$SHIM_DIR/../code/debug/native_debug_switches.c" -o "$tmp/sw.o"
"$CC" $ARCH -I"$ROOT" -I"$SHIM_DIR" -c "$table" -o "$tmp/table.o"
"$CC" $ARCH -I"$ROOT" -I"$SHIM_DIR" -c "$ROOT/test_clock_stub.c" -o "$tmp/clock.o"
"$CC" $ARCH -I"$ROOT" -c "$tmp/driver.c" -o "$tmp/driver.o"
"$CC" $ARCH -no-pie "$tmp/driver.o" "$tmp/game.o" "$tmp/trace.o" "$tmp/sw.o" "$tmp/table.o" "$tmp/clock.o" \
    -ldl -lpthread -o "$tmp/run_trace"

out=$("$tmp/run_trace" 2>&1)
printf '%s\n' "$out" | grep -Fq 'boot-shim: host_shim host_shim shimmed shimmed_alias'
printf '%s\n' "$out" | grep -Fq 'boot-step: 1/8 beta'
printf '%s\n' "$out" | grep -Fq 'boot-step: 2/8 alpha'
printf '%s\n' "$out" | grep -Fq 'boot-step: 3/8 delta'
printf '%s\n' "$out" | grep -Fq 'boot-step: census 3/8 hit, 4 watched'

echo "test_trace: ok"
