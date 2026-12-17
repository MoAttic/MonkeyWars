#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Test ELF64 objects in the native boot image builder (image_build) and codewords gate.
set -eu

BUILDER=""
CODEWORDS=""
CC=""
WORK=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --builder) BUILDER=$2; shift 2 ;;
        --codewords) CODEWORDS=$2; shift 2 ;;
        --compiler) CC=$2; shift 2 ;;
        --work) WORK=$2; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
[ -n "$BUILDER" ] && [ -n "$CC" ] && [ -n "$WORK" ] || {
    echo "usage: test_boot_image_elf64.sh --builder BIN --codewords BIN --compiler CC --work DIR" >&2
    exit 2
}

SHIM=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd -P)
BOOT="$SHIM/boot"
mkdir -p "$WORK"
tmp=$(mktemp -d "$WORK/elf64.XXXXXX")
trap 'rm -rf -- "$tmp"' EXIT

export N64C_PORT_DIR="$BOOT/fixtures"
mkdir -p "$tmp/source/versions/test" "$tmp/source/src" "$tmp/out"

cat > "$tmp/source/layout.json" <<'EOF'
{"overlays": [], "versions": {"test": [{"section": ".span", "vma": "0x80001000", "lma": "0x1000", "units": [["src/W.CPP", ".data"]]}]}}
EOF

cat > "$tmp/source/versions/test/symbol_addrs.txt" <<'EOF'
words = 0x80001000; // rom:0x1000
tp = 0x80001010; // rom:0x1010
plain = 0x80001020; // rom:0x1020
guest_table = 0x80001028; // rom:0x1028
target = 0x80002000; //
callback = 0x80200000; // type:func rom:0x5000
absent = 0x80200100; // type:func rom:0x5100
EOF

cat > "$tmp/source/src/W.CPP" <<'EOF'
extern void callback(void);
extern void absent(void);
extern unsigned int target;
void (*words[2])(void) = {callback, absent};
unsigned int *tp[2] = {&target, 0};
unsigned int plain[2] = {5, 6};
EOF

cat > "$tmp/project.json" <<'EOF'
{"version": "test", "rdram_bytes": "0x400000", "sources": [], "data": {}, "bindings": {}, "stops": {}}
EOF

cat > "$tmp/guest_table.S" <<'EOF'
.section .data.guest_table,"aw",@progbits
.globl guest_table
.type guest_table,@object
.size guest_table,16
guest_table:
.long callback
.long 0x11223344
.long target+8
.long 0
EOF

cat > "$tmp/linked.c" <<'EOF'
int calls;
void callback(void) { calls++; }
EOF

"$CC" -m64 -c -fdata-sections -ffunction-sections -x c "$tmp/source/src/W.CPP" -o "$tmp/wide.o"
"$CC" -m64 -c -fdata-sections -ffunction-sections "$tmp/guest_table.S" -o "$tmp/table.o"
"$CC" -m64 -c -fdata-sections -ffunction-sections "$tmp/linked.c" -o "$tmp/linked.o"

printf '%s\n%s\n' "$tmp/wide.o" "$tmp/table.o" > "$tmp/objects.txt"
printf '%s\n' "$tmp/linked.o" > "$tmp/linked.txt"

"$BUILDER" --source "$tmp/source" --manifest "$tmp/project.json" \
    --objects "$tmp/objects.txt" --linked "$tmp/linked.txt" --output "$tmp/out"

grep -Fq 'n64c_boot_callbacks[] = {' "$tmp/out/image.c"
grep -Fq 'n64c_boot_callback_slots[] = {' "$tmp/out/image.c"

# Compile and run the generated ELF64 image + callback table harness with -Werror.
cat > "$tmp/harness.c" <<'EOF'
#include <stdio.h>
#include <string.h>
#include "boot.h"
#include "core/n64c_memory.h"
extern long long absent(void);
int calls;
void callback(void) { calls++; }
long long n64c_boot_missing(const char *name) { printf("boot-missing %s\n", name); return 0; }
int main(void) {
    for (size_t i = 0; i < n64c_boot_callback_count; i++)
        if (n64c_boot_callbacks[i].token != (N64C_CALLBACK_TAG | (u32)(i + 1)) || !n64c_boot_callbacks[i].function)
            return 1;
    if (n64c_boot_callbacks[0].function != (N64cCallbackFn)absent) return 2;
    if (n64c_boot_callbacks[1].function != (N64cCallbackFn)callback) return 3;
    for (size_t i = 0; i < n64c_boot_callback_slot_count; i++) {
        const N64cCallbackSlot *slot = &n64c_boot_callback_slots[i];
        unsigned long long word = 0;
        memcpy(&word, n64c_boot_image_bytes + slot->offset, slot->width);
        if (word != slot->token) return 4;
        N64cCallbackFn function = n64c_boot_callbacks[(slot->token & N64C_CALLBACK_MASK) - 1].function;
        if (function != (N64cCallbackFn)absent) function();
    }
    printf("slots=%zu calls=%d\n", n64c_boot_callback_slot_count, calls);
    return calls == 2 ? 0 : 5;
}
EOF

"$CC" -m64 -Wall -Wextra -Werror -I"$SHIM" -I"$BOOT" \
    "$tmp/out/image.c" "$tmp/harness.c" -o "$tmp/harness"
out=$("$tmp/harness")
printf '%s\n' "$out" | grep -Fq 'slots=3 calls=2'

# Verify native codewords gate accepts the ELF64 callback slots.
if [ -n "$CODEWORDS" ]; then
    cat > "$tmp/cw.tsv" <<'EOF'
rom	address	word	target	container
0x1000	0x80001000	0x80200000	callback	words
0x1008	0x80001008	0x80200100	absent	words
0x1028	0x80001028	0x80200000	callback	guest_table
EOF
    "$CODEWORDS" check --table "$tmp/cw.tsv" --image "$tmp/out" --source "$tmp/source" --version test >/dev/null
fi

# Verify refusal of callback with non-zero addend is recorded in image.json.
cat > "$tmp/bad_addend.S" <<'EOF'
.section .data.guest_table,"aw",@progbits
.globl guest_table
.type guest_table,@object
.size guest_table,4
guest_table:
.long callback+4
EOF
"$CC" -m64 -c "$tmp/bad_addend.S" -o "$tmp/bad_addend.o"
printf '%s\n' "$tmp/bad_addend.o" > "$tmp/bad_objs.txt"
"$BUILDER" --source "$tmp/source" --manifest "$tmp/project.json" \
    --objects "$tmp/bad_objs.txt" --linked "$tmp/linked.txt" --output "$tmp/out_bad"
grep -Fq '"guest_table": "callback word with a code offset"' "$tmp/out_bad/image.json"
grep -Fq '"symbols": 0' "$tmp/out_bad/image.json"

echo "test_boot_image_elf64: ok"
