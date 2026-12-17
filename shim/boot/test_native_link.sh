#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Use actual nm records for closure, placeholder retirement, alias fixpoint,
# clean provider filtering and zero-storage checks.
set -eu
tool=$1
cc=$2
work=$(mktemp -d "$PWD/link-fixture.XXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
export N64C_PORT_DIR="$PWD"
unset N64C_SYMBOL_PREFIX N64C_NM N64C_COFF
mkdir -p src/GAME versions/us-rev1 shim
: > shim-bindings.txt
: > plan.txt
: > image.ld
echo '{}' > image.json
cat > manifest.json <<'JSON'
{
 "entry":"game_entry","sources":[],"bindings":{},"stops":{},"data":{"marker":"0x80000100"},
 "version":"us-rev1","rdram_bytes":"0x400000","rom_bytes":4096,"video_clock_hz":48681812,
 "source_pin":"abcdef0123456789abcdef0123456789abcdef01",
 "dumps":[{"id":"us-rev1","size":4096,"supported":true,
 "sha256":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"}],
 "loads":[{"symbol":"marker","rom":256,"bytes":16,"kind":"swap32","evidence":"fixture"}],
 "blob_layouts":[{"blob":"packed","kind":"graph","root":"Box","evidence":"fixture",
 "types":{"Box":{"directory":[null,"Items"]},"Items":{"leaf":"Item"},"Item":{"fields":"2 2 @0:Pair"},"Pair":{"fields":"4 2 2"}}}]
}
JSON
cat > blobs.toml <<'TOML'
[blob."packed"]
codec = "rnc1"
rom."us-rev1" = [[0x500, 0x540]]
[blob."split"]
codec = "none"
rom."us-rev1" = [[0x700, 0x710], [0x720, 0x730]]
TOML
cat > versions/us-rev1/symbol_addrs.txt <<'PINS'
marker = 0x80000100;
D_80100000 = 0x80104000;
D_00200300 = 0x00200300;
func_80200300_de = 0x80200300; // type:func
func_80200400_de = 0x80200400; // type:func
platform_call = 0x80200500; // type:func
PINS
compile_unit() {
    echo "$2" > "$1.c"
    "$cc" -c "$1.c" -o "$1.o"
}
compile_unit entry 'extern void a(void); void game_entry(void) { a(); }'
compile_unit a 'extern void b(void); void a(void) { b(); }'
compile_unit b 'extern int D_80100000, D_00200300, platform_call(void); void b(void) { D_80100000 = D_00200300 + platform_call(); }'
compile_unit c 'extern void func_unreachable(void); void c(void) { func_unreachable(); }'
compile_unit alias 'extern void func_80200400_de(void); void func_80200300_de(void) { func_80200400_de(); }'
compile_unit platform 'int platform_call(void) { return 1; }'
echo 'void func_80200300_de(void) {}' > src/GAME/alias.CPP
echo entry.o > linked-objects.txt
printf '%s\n' a.o b.o c.o alias.o > members.txt
sed 's/"stops":{}/"stops":{"a":"placeholder"}/' manifest.json > input.json
generate() {
    "$tool" autogen --shim shim --source . --manifest input.json --members members.txt \
        --boot . --plan plan.txt --output effective.json --libs platform.o
}
generate
grep -F '"pulled": 3' effective.report.json
grep -F '"D_00200300": "func_80200300_de"' effective.json
grep -F '"D_80100000": "0x80104000"' effective.json
grep -F '"func_80200400_de": "no C definition at abcdef0' effective.json
if grep -E 'platform_call|placeholder|func_unreachable' effective.json; then exit 1; fi
grep -F placeholder input.json
"$cc" -std=c99 -pedantic-errors -Werror -c autodata.c -o autodata.o
test -z "$(nm --defined-only autodata.o)"
bindings() {
    "$tool" bindings --shim shim --source . --manifest "$1" --output out
}
bindings effective.json
grep -F 'EXTERN(func_80200300_de) D_00200300 = func_80200300_de;' out/bindings.ld
grep -F 'N64C_RES_GRAPH, "D:-,2;F:2 2 @0:3;L:1;F:4 2 2"' out/bindings.c
test "$(grep -c 'N64C_RES_UNTYPED, "split"' out/bindings.c)" = 2
cp out/bindings.c before.c
cp out/bindings.ld before.ld
for change in 's/0x80000100/0x80000104/' 's/@0:Pair/@0:Missing/' 's/swap32/unknown/' 's/"bytes": 16/"bytes": 13/'; do
    sed "$change" effective.json > invalid.json
    if bindings invalid.json; then exit 1; fi
    cmp before.c out/bindings.c
    cmp before.ld out/bindings.ld
done
N64C_SYMBOL_PREFIX=_ bindings effective.json
grep -F 'EXTERN(_func_80200300_de) _D_00200300 = _func_80200300_de;' out/bindings.ld
# A release builds only from clean providers, even if the old name is otherwise routable.
sed 's/"sources":\[\]/"sources":[],"audio_release_excluded":["func_80200400_de"]/' manifest.json > input.json
if generate; then exit 1; fi
