#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify decomp object cache defaults never point into HOME and respect precedence.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)
DECOMP_CMAKE="$HERE/decomp.cmake"
DECOMP_CACHE_CMAKE="$HERE/decomp_cache.cmake"

# 1. Static checks on decomp.cmake and decomp_cache.cmake.
grep -Fq "decomp_cache.cmake" "$DECOMP_CMAKE"
grep -Fq "rage_decomp_configure_caches()" "$DECOMP_CMAKE"
! grep -Fq '$ENV{HOME}' "$DECOMP_CMAKE"
! grep -Fq '$ENV{HOME}' "$DECOMP_CACHE_CMAKE"

grep -Fq 'list(FIND unit_flags -include unit_include_at)' "$DECOMP_CMAKE"
grep -Fq 'list(REMOVE_AT unit_flags ${unit_include_at} ${unit_include_end})' "$DECOMP_CMAKE"
grep -Fq -- '-include "${decomp_clang_compat}")' "$DECOMP_CMAKE"

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

probe() {
    case_dir="$tmp/case_$1"
    pre_snippet=$2
    env_cache=$3
    env_ccache=$4
    shift 4
    mkdir -p "$case_dir/src"
    cat > "$case_dir/src/CMakeLists.txt" <<EOF
cmake_minimum_required(VERSION 3.20)
project(decomp_cache_probe NONE)
$pre_snippet
include("$DECOMP_CACHE_CMAKE")
rage_decomp_configure_caches()
message(STATUS "OBJECT=[\${RAGE_DECOMP_OBJECT_CACHE}]")
EOF
    fake_home="$case_dir/fake-home"
    out=$(env -u RAGE_DECOMP_CACHE_DIR -u CCACHE_DIR HOME="$fake_home" \
        ${env_cache:+RAGE_DECOMP_CACHE_DIR="$env_cache"} \
        ${env_ccache:+CCACHE_DIR="$env_ccache"} \
        cmake -S "$case_dir/src" -B "$case_dir/bld" "$@")
    val=$(printf '%s\n' "$out" | sed -n 's/^-- OBJECT=\[\(.*\)\]$/\1/p')
    printf '%s\n' "$val"
}

# 2. CMake var RAGE_DECOMP_CACHE_DIR wins.
got=$(probe 1 "" "/env/decomp-cache" "/env/buildcache/ccache" "-DRAGE_DECOMP_CACHE_DIR=/arg/decomp-cache/")
[ "$got" = "/arg/decomp-cache/rage-decomp-objects" ]

# 3. Env RAGE_DECOMP_CACHE_DIR beats CCACHE_DIR.
got=$(probe 2 "" "/env/decomp-cache/" "/env/buildcache/ccache")
[ "$got" = "/env/decomp-cache/rage-decomp-objects" ]

# 4. CCACHE_DIR parent used when RAGE_DECOMP_CACHE_DIR unset.
got=$(probe 3 "" "" "/var/buildcache/host/ccache/")
[ "$got" = "/var/buildcache/host/rage-decomp-objects" ]

# 5. Binary dir fallback never uses HOME.
got=$(probe 4 "" "" "")
[ "$got" = "$tmp/case_4/bld/.cache/rage-decomp-objects" ]

# 6. Root-level CCACHE_DIR falls back to binary dir.
got=$(probe 5 "" "" "/ccache")
[ "$got" = "$tmp/case_5/bld/.cache/rage-decomp-objects" ]

# 7. Explicit empty string disables cache.
got=$(probe 6 "" "" "/var/buildcache/host/ccache" "-DRAGE_DECOMP_OBJECT_CACHE=")
[ "$got" = "" ]

# 8. Explicit override is preserved.
got=$(probe 7 "" "/env/decomp-cache" "" "-DRAGE_DECOMP_OBJECT_CACHE=/custom/obj")
[ "$got" = "/custom/obj" ]

# 9. Legacy forced empty object cache recovers default.
got=$(probe 8 'set(RAGE_DECOMP_OBJECT_CACHE "" CACHE PATH "" FORCE)' "" "/var/buildcache/host/ccache")
[ "$got" = "/var/buildcache/host/rage-decomp-objects" ]

echo "test_decomp_cache: ok"
