# SPDX-License-Identifier: GPL-3.0-or-later
# The proof build: the one build the lockstep proof and the record gate both read. It is the debug flavour (RAGE_DEBUG_SWITCHES
# on, code/debug/dbg_public.h) of each architecture, in build/ci-proof-<arch>/game of the checkout. The shipped build links the
# empty stand-ins of the same units and no other unit differs, so the proof is a statement about the shipped game's code and
# no step reads a build the other did not.
# Sourced by the CI scripts from the checkout root. It needs JOBS (the width a build takes) and RAGE_DEPS_DIR (the pinned
# dependency sources, an absolute folder).
# proof_dir ARCH             the build folder of ARCH (i386 or x86_64)
# proof_build ARCH [JOBS [TARGET]]   configures it when its inputs changed since the last configure, then builds TARGET (the
#                                    whole build, tests included, when none is named)

proof_dir() { printf 'build/ci-proof-%s/game' "$1"; }

proof_preset() {
    case "$1" in
        i386) printf 'linux-i386-release' ;;
        x86_64) printf 'linux-x86_64-release' ;;
        *) echo "proof_build: no architecture named $1 (i386 or x86_64)" >&2; return 2 ;;
    esac
}

# The stamp of a configure: the preset, the deps dir and the text of every CMakeLists.txt, *.cmake and CMakePresets.json outside build/.
proof_stamp() {
    { printf '%s\n%s\n' "$1" "$RAGE_DEPS_DIR"
      find . -path ./build -prune -o -type f \( -name CMakeLists.txt -o -name '*.cmake' -o -name 'CMakePresets.json' \) -print0 | sort -z | xargs -0 -r cat
    } | cksum
}

proof_build() {
    : "${RAGE_DEPS_DIR:?RAGE_DEPS_DIR is unset: set it to the absolute folder of the pinned dependency sources}"
    arch=$1
    jobs=${2:-${JOBS:?JOBS is unset: set JOBS to the build width}}
    preset=$(proof_preset "$arch") || return 2
    dir=$(proof_dir "$arch")
    stamp=$(proof_stamp "$preset")
    if [ -f "$dir/CMakeCache.txt" ] && [ -f "$dir/.proof-configure-stamp" ] && [ "$(cat "$dir/.proof-configure-stamp")" = "$stamp" ]; then
        echo "proof_build: $arch configure unchanged, skipped"
    else
        launcher=
        if [ -z "${CMAKE_C_COMPILER_LAUNCHER:-}" ] && command -v ccache >/dev/null 2>&1; then
            launcher="-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache"
        fi
        # A configure that fails leaves no stamp of an older one behind.
        rm -f -- "$dir/.proof-configure-stamp"
        # shellcheck disable=SC2086
        cmake --preset "$preset" -DRAGE_INSTALL_TEST=ON -DRAGE_DEBUG_SWITCHES=ON -DRAGE_DEPS_DIR="$RAGE_DEPS_DIR" \
            -DRAGE_DEPS_OFFLINE=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DRAGE_DECOMP_ROM= $launcher -B "$dir" || return 1
        printf '%s' "$stamp" > "$dir/.proof-configure-stamp"
    fi
    # shellcheck disable=SC2086
    nice cmake --build "$dir" --parallel "$jobs" ${3:+--target "$3"} -- -k 0
}
