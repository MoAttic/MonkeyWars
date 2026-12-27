#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/layer-audit.sh with a faked ctest and a throwaway repository: nothing real runs.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
AUDIT="$HERE/layer-audit.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
# The scratch may sit inside a checkout: git looks for no repository above it.
GIT_CEILING_DIRECTORIES=$(CDPATH= cd -- "$tmp" && pwd -P)
export GIT_CEILING_DIRECTORIES

mkdir -p "$tmp/bin" "$tmp/repo/tests/x" "$tmp/repo/tools/ci" "$tmp/build/CMakeFiles/3.0"
# The fake ctest prints the listing the audit reads: $LISTING.
cat > "$tmp/bin/ctest" <<'EOF'
#!/bin/sh
cat -- "$LISTING"
exit "${CTEST_RC:-0}"
EOF
chmod +x "$tmp/bin/ctest"
PATH="$tmp/bin:$PATH"
export PATH
LISTING="$tmp/listing"
export LISTING
LAYER_AUDIT_ROOT="$tmp/repo"
export LAYER_AUDIT_ROOT
listing() { # name labels...
    printf 'Test command: x\nWorking Directory: y\nLabels: %s\n  Test #1: %s\n' "$2" "$1"
}
repo() { git -C "$tmp/repo" add -A; }
git -C "$tmp/repo" init -q
git -C "$tmp/repo" config user.name mo
git -C "$tmp/repo" config user.email me@itsmo.me
printf 'int main(void) { return 0; }\n' > "$tmp/repo/tests/x/t.c"
printf 'add_test(NAME fast_ok COMMAND t)\n' > "$tmp/repo/tests/x/CMakeLists.txt"
repo
ok() { sh "$AUDIT" mocking "$tmp/build" > "$tmp/out" 2>&1 || { cat "$tmp/out"; echo "FAIL: $1" >&2; exit 1; }; }
nok() { if sh "$AUDIT" mocking "$tmp/build" > "$tmp/out" 2>&1; then echo "FAIL: $1" >&2; exit 1; fi; grep -q "$2" "$tmp/out" || { cat "$tmp/out"; echo "FAIL: no '$2' for $1" >&2; exit 1; }; }

# 1. A mocked fast test passes.
listing fast_ok unit > "$LISTING"
ok "a mocked unit test failed"

# 2. A test in a fast and a slow layer fails, and so does a test with no layer.
listing both "unit;slice" | sed 's/;/ /' > "$LISTING"
nok "a double layer" "fast and a slow layer"
listing nolayer crash > "$LISTING"
nok "no layer" "has no layer"

# 3. A unit test whose add_test names a ROM fails, and passes once it is slice.
printf 'add_test(NAME rom_t COMMAND t "${RAGE_DECOMP_ROM}")\n' > "$tmp/repo/tests/x/CMakeLists.txt"
repo
listing rom_t unit > "$LISTING"
nok "a ROM unit test" "real ROM"
listing rom_t slice > "$LISTING"
ok "a slice ROM test failed"

# 4. Real hardware and the real disk in a test source fail until listed.
printf 'void f(void) { SDL_Init(SDL_INIT_VIDEO); }\n' > "$tmp/repo/tests/x/t.c"
repo
listing fast_ok unit > "$LISTING"
nok "hardware" "real hardware"
printf 'hardware tests/x/t.c\n' > "$tmp/repo/tools/ci/mock-audit-allow.txt"
repo
ok "a listed hardware file failed"
printf 'void f(void) { fopen("/etc/passwd", "r"); }\n' > "$tmp/repo/tests/x/t.c"
repo
nok "disk" "real disk"

# 5. A script that defaults to gcc fails.
printf 'int main(void) { return 0; }\n' > "$tmp/repo/tests/x/t.c"
printf 'CC="${CC:-gcc}"\n' > "$tmp/repo/tests/x/run.sh"
repo
nok "gcc default" "gcc"

# 6. The compiler mode needs Clang and, with sanitizers, the cache switches.
printf 'set(CMAKE_C_COMPILER_ID "GNU")\n' > "$tmp/build/CMakeFiles/3.0/CMakeCCompiler.cmake"
printf 'RAGE_SANITIZERS:BOOL=ON\nCMAKE_COMPILE_WARNING_AS_ERROR:BOOL=ON\n' > "$tmp/build/CMakeCache.txt"
if sh "$AUDIT" compiler "$tmp/build" sanitizers > "$tmp/out" 2>&1; then echo "FAIL: gcc passed" >&2; exit 1; fi
printf 'set(CMAKE_C_COMPILER_ID "Clang")\n' > "$tmp/build/CMakeFiles/3.0/CMakeCCompiler.cmake"
sh "$AUDIT" compiler "$tmp/build" sanitizers > "$tmp/out" 2>&1 || { cat "$tmp/out"; echo "FAIL: Clang with sanitizers failed" >&2; exit 1; }
printf 'RAGE_SANITIZERS:BOOL=OFF\nCMAKE_COMPILE_WARNING_AS_ERROR:BOOL=ON\n' > "$tmp/build/CMakeCache.txt"
if sh "$AUDIT" compiler "$tmp/build" sanitizers > "$tmp/out" 2>&1; then echo "FAIL: sanitizers off passed" >&2; exit 1; fi
# A misspelt third argument must not skip the sanitizer checks.
if sh "$AUDIT" compiler "$tmp/build" sanitizer > "$tmp/out" 2>&1; then echo "FAIL: a misspelt argument passed" >&2; exit 1; fi

# 7. A ctest that fails after it listed some tests stops the audit.
rm -f -- "$tmp/repo/tests/x/run.sh" "$tmp/repo/tools/ci/mock-audit-allow.txt"
printf 'add_test(NAME fast_ok COMMAND t)\n' > "$tmp/repo/tests/x/CMakeLists.txt"
repo
listing fast_ok unit > "$LISTING"
ok "the reset tree failed"
if (CTEST_RC=8; export CTEST_RC; sh "$AUDIT" mocking "$tmp/build" > "$tmp/out" 2>&1); then echo "FAIL: a failing ctest passed" >&2; exit 1; fi

# 8. Paths with spaces and non ASCII names are audited.
printf 'void f(void) { SDL_Init(SDL_INIT_VIDEO); }\n' > "$tmp/repo/tests/x/my test.c"
repo
nok "a test source with a space" "my test.c touches real hardware"
printf 'hardware tests/x/my test.c\n' > "$tmp/repo/tools/ci/mock-audit-allow.txt"
ok "a listed file with a space failed"
mv -- "$tmp/repo/tests/x/my test.c" "$tmp/repo/tests/x/té.c"
repo
nok "a non ASCII test source" "té.c touches real hardware"
rm -f -- "$tmp/repo/tests/x/té.c" "$tmp/repo/tools/ci/mock-audit-allow.txt"
mkdir -p "$tmp/repo/tests/a b"
printf 'add_test(NAME other COMMAND t)\n' > "$tmp/repo/tests/a b/CMakeLists.txt"
printf 'add_test(NAME rom_t COMMAND t "${RAGE_DECOMP_ROM}")\n' > "$tmp/repo/tests/x/CMakeLists.txt"
repo
listing rom_t unit > "$LISTING"
nok "a ROM test after a directory with a space" "rom_t reaches a real ROM"

# 9. A test name with a dash or a dot is matched whole.
printf 'add_test(NAME rom-t.usa COMMAND t "${RAGE_DECOMP_ROM}")\n' > "$tmp/repo/tests/x/CMakeLists.txt"
repo
listing rom-t.usa unit > "$LISTING"
nok "a dashed ROM test name" "rom-t.usa reaches a real ROM"

# 10. A root that is no git checkout lists no source, so it is refused.
rm -rf -- "$tmp/repo/.git"
listing fast_ok unit > "$LISTING"
if sh "$AUDIT" mocking "$tmp/build" > "$tmp/out" 2>&1; then echo "FAIL: a tree without git passed" >&2; exit 1; fi
echo "layer-audit: ok"
