#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify an initializer against a synthetic big-endian cartridge and reject stale evidence.
set -eu
builder=$1
cc=$2
work=$(mktemp -d "$PWD/image-build.XXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
mkdir -p versions/test
echo 'table = 0x80001000; // rom:0x0' > versions/test/symbol_addrs.txt
echo '{"overlays":[],"versions":{"test":[]}}' > layout.json
printf '\021\042\063\104' > cartridge
echo 'unsigned int table = 0x11223344;' > data.c
"$cc" -c data.c -o data.o
echo data.o > objects
: > linked
digest() { sha256sum | cut -d' ' -f1; }
cat > manifest <<JSON
{
  "version":"test", "rdram_bytes":"0x400000", "data":{"table":"0x80001000"},
  "dumps":[{"id":"test","sha256":"$(digest < cartridge)"}],
  "release_image_sha256":"$(digest < linked)",
  "loads":[{"symbol":"table","rom":"0x0","bytes":4,"kind":"u32","replaces_image":true,
            "verified_cart":true,"typed_sha256":"$(printf 'table:0x0:4:\104\063\042\021' | digest)"}]
}
JSON
build() {
    "$builder" --source . --manifest manifest --objects objects --linked linked --output out "$@"
}
build --rom cartridge
test ! -s out/image.bin
printf '\000' >> cartridge
if build --rom cartridge 2>error; then exit 1; fi
grep -q 'verified base cartridge' error
echo 'unsigned int table = 0x11223345;' > data.c
"$cc" -c data.c -o data.o
if build 2>error; then exit 1; fi
grep -q 'typed cartridge initializer changed' error
printf '\177ELF' > data.o
if build 2>error; then exit 1; fi
grep -q 'invalid object range' error
