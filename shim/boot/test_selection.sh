#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
select_units=$1
archive=$2
cc=$3
work=$(mktemp -d "$PWD/selection.XXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
mkdir -p src/LIBAUDIO src/SDK versions/test versions/other
echo 'osThing = 0x802ae040; // type:func' > versions/test/symbol_addrs.txt
cp versions/test/symbol_addrs.txt versions/other/symbol_addrs.txt
echo 'void osThing(void) {}' > src/os.c
echo 'void projectOwned(void) {}' > src/SDK/owned.c
echo 'INCLUDE_ASM("source", func_802AE100);' > src/asm.c
echo '/* void osThing(void) {} */ int f(void) {return 1;}' > src/code.c
printf '%s\n' src/A.c src/M.CPP src/SDK/owned.c src/asm.c src/code.c src/os.c > inputs
echo 'int fold(void) {return 1;}' > src/M.CPP
echo 'int data = 1;' > src/A.c
cp src/A.c src/B.c
cp src/A.c src/OTHER.c
cp src/A.c src/SETUP.c
cp src/A.c src/LIBAUDIO/a.c
echo '{"version":"test","game_in_sdk_range":{"projectOwned":"fixture"},"sources":["src/M.CPP","src/B.c","src/os.c"]}' > project
cat > layout.json <<'JSON'
{"overlays":[["menu","0x80400000"]],"versions":{
 "test":[
 {"section":"resident","vma":"0x80000000","lma":"0x0","units":[
 ["src/M.CPP",".data"],["src/B.c",".data"],["src/A.c",".data"],["src/LIBAUDIO/a.c",".rodata"]]},
 {"section":"menu","vma":"0x80400000","lma":"0x6000","units":[
 ["src/M.CPP",".text"],["src/M.CPP",".bss"],["src/SETUP.c",".sdata"]]}],
 "other":[{"section":"menu","vma":"0x80400000","lma":"0x8000","units":[["src/OTHER.c",".data"]]}]}}
JSON
test "$("$select_units" . project data inputs selected boot --no-sdk-audio)" = 'src/A.c;src/M.CPP;src/SETUP.c'
printf '%s\n' src/A.c src/SETUP.c > expected
cmp expected data
printf '%s\n' src/SDK/owned.c src/code.c > expected
cmp expected selected
printf '%s\n' src/M.CPP src/B.c > expected
cmp expected boot
echo '{"version":"test","sources":["src/LIBAUDIO/a.c"]}' > forbidden
if "$select_units" . forbidden data inputs selected boot --no-sdk-audio; then exit 1; fi
test "$("$select_units" . project data inputs selected boot)" = 'src/A.c;src/LIBAUDIO/a.c;src/M.CPP;src/SETUP.c'
echo '{"version":"other","sources":[]}' > other
test "$("$select_units" . other data inputs selected boot)" = 'src/A.c;src/B.c;src/LIBAUDIO/a.c;src/OTHER.c'
echo '{"version":"missing","sources":[]}' > missing
if "$select_units" . missing data inputs selected boot; then exit 1; fi
for path in src/DATA/AUDIO/AUDIO/ALSAVEPULL.c src/ENGINE/AUDIO/AUDIOMGR/AUDIOMGR.c src/ENGINE/AUDIO/AUDIOMGR/AUDIOMGR_WORKER_DMA_AND_FRAME.c; do
    sed "s|src/LIBAUDIO/a.c|$path|" forbidden > renamed
    if "$select_units" . renamed data inputs selected boot --no-sdk-audio 2>err; then exit 1; fi
    grep -q "legacy audio unit" err
done
mkdir -p src/ENGINE/AUDIO/SOUND
echo "int keep_me(void) {return 1;}" > src/ENGINE/AUDIO/SOUND/SOUND.c
sed "s|src/LIBAUDIO/a.c|src/ENGINE/AUDIO/SOUND/SOUND.c|" forbidden > retained
"$select_units" . retained data inputs selected boot --no-sdk-audio >/dev/null
grep -Fxq src/ENGINE/AUDIO/SOUND/SOUND.c boot
# A second initialized placement of the same overlay unit must fail.
cat > layout.json <<'JSON'
{"overlays":[["a","1"],["b","1"]],"versions":{"test":[
 {"section":"a","vma":"1","lma":"1","units":[["src/A.c",".data"]]},
 {"section":"b","vma":"1","lma":"2","units":[["src/A.c",".data"]]}]}}
JSON
if "$select_units" . project data inputs selected boot 2>err; then exit 1; fi
grep -q 'two sections' err
printf '%s\n' src/A.c src/B.c > plan
echo boot.o > closure
"$cc" -c src/A.c -o src/A.c.o
: >src/B.c.o
sh "$archive" ar ranlib plan . closure lib.a members linked
test "$(ar t lib.a)" = A.c.o
test "$(cat members)" = ./src/A.c.o
cat closure members > expected
cmp expected linked
cp lib.a first.a
if sh "$archive" ar false plan . closure lib.a members linked; then exit 1; fi
cmp first.a lib.a
: > plan
sh "$archive" ar ranlib plan . closure lib.a members linked
test -z "$(ar t lib.a)"
cmp linked closure

# SDK-free release policy excludes the original library and all names of a replaced address.
cat > release <<'JSON'
{"version":"test","sources":["src/M.CPP","src/LIBAUDIO/a.c"],"sdk_library":{"functions":["retired"],"evidence":"fixture"},
 "audio_abi":{},"data":{},"loads":[],"bindings":{"retired":"old"},"stops":{"physical":"old"}}
JSON
cat > facts <<'JSON'
{"version":"test","release_image_sha256":"fixture","exclude":["osThing"],
 "objects":[{"symbol":"typed","guest":"0x80001234","rom":"0x234","kind":"u32","bytes":4,"typed_sha256":"fixture"},
 {"symbol":"overlay","overlay":true,"guest":"0x80400000","rom":"0x1234","bytes":16}]}
JSON
echo 'physical = 0x002ae040;' >> versions/test/symbol_addrs.txt
echo 'audio=provider' > rules
"$select_units" release . release facts rules > manifest
for key in retired physical provider osThing typed overlay replaces_image; do
    grep -q "\"$key\"" manifest
done
if grep -E 'LIBAUDIO|sdk_library|audio_abi|"old"' manifest; then exit 1; fi
sed 's/"data":{}/"data":{"typed":"0x80001234"}/' release > duplicate
if "$select_units" release . duplicate facts rules 2>err; then exit 1; fi
grep -q 'already bound' err
if "$select_units" release . other facts rules 2>err; then exit 1; fi
grep -q 'unsupported release version' err
echo 'bad' > rules
if "$select_units" release . release facts rules 2>err; then exit 1; fi
grep -q 'invalid binding' err
echo 'D_conflict = 0x80000000;' >> versions/test/symbol_addrs.txt
echo 'D_conflict = 0x80000004;' > versions/test/aliases.txt
if "$select_units" release . release facts rules 2>err; then exit 1; fi
grep -q 'conflicting pinned address' err
