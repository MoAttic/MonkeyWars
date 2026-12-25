# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by the scripts that start runner scenarios. The ROM packs are extracted once into
# <run root>/pack-cache/<key>, set read only, and every run links to them: a run never gets the ROM and never holds a
# .pk3 of its own. Each run works in a fresh folder under <run root>/runs. The caller removes it when the run passed and
# keeps it when the run failed. The key hashes the ROM and the packaging/native sources. Needs flock.

# Lines a passing run never prints: a frame the menus refused to draw, a refused music track or a closed audio plugin.
RUN_REFUSALS='the menus were refused|music refused|audio: open failed'

run_die() { echo "run_folder: $*" >&2; exit 2; }

# run_root DIR: makes the run root and prints its physical path, so that the pack links stay valid from any folder.
run_root() {
    mkdir -p -- "$1/runs" "$1/pack-cache"
    (CDPATH='' cd -- "$1" && pwd -P)
}

run_pack_key() { # ROM SOURCE_DIR
    [ -d "$2/packaging/native" ] || run_die "no packaging/native under $2"
    {
        sha256sum < "$1"
        (cd "$2/packaging/native" && find . -type f \( -name '*.c' -o -name '*.h' -o -name '*.H' \) | LC_ALL=C sort |
            while IFS= read -r f; do printf '%s\n' "$f"; sha256sum < "$f"; done)
    } | sha256sum | cut -c1-16
}

run_pack_remove() { # DIR
    [ ! -e "$1" ] || { chmod -R u+w -- "$1" && rm -rf -- "$1"; }
}

# run_pack ROOT RUNNER ROM SOURCE_DIR TIMEOUT REBUILD: makes the shared packs of this key, once for all callers.
# Sets PACK_KEY, PACK_GAMES (the read only games folder), PACK_EXTRACTED (true or false) and PACK_SECONDS.
run_pack() {
    PACK_KEY=$(run_pack_key "$3" "$4")
    pack_entry=$1/pack-cache/$PACK_KEY
    PACK_GAMES=$pack_entry/games
    PACK_EXTRACTED=false
    PACK_SECONDS=0.00
    exec 9> "$pack_entry.lock"
    flock 9
    [ "$6" = 0 ] || run_pack_remove "$pack_entry"
    if [ ! -d "$PACK_GAMES" ]; then
        staging=$pack_entry.tmp
        run_pack_remove "$staging"
        mkdir -p "$staging/user/roms"
        cp -- "$3" "$staging/user/roms/"
        t0=$(date +%s.%N)
        rc=0
        # The roms inbox extracts the packs at startup. The short menus scenario then ends the run.
        SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$5" "$2" --runner menus \
            --runner-report "$staging/report.json" --user-dir "$staging/user" > "$staging/log" 2>&1 9>&- || rc=$?
        PACK_SECONDS=$(awk -v a="$t0" -v b="$(date +%s.%N)" 'BEGIN { printf "%.2f", b - a }')
        if [ "$rc" -ne 0 ]; then
            echo "pack extraction failed (rc=$rc):" >&2
            cat -- "$staging/log" >&2
            run_pack_remove "$staging"
            exit 1
        fi
        if [ -z "$(find "$staging/user/games" -type f -name '*.pk3' 2>/dev/null)" ]; then
            run_pack_remove "$staging"
            echo "pack extraction succeeded but produced no .pk3 packs" >&2
            exit 1
        fi
        # Only the packs are published, in one rename, so a half made entry is never read. The entry itself stays writable:
        # a folder without write permission cannot move to a new parent.
        mkdir "$staging/entry"
        mv -- "$staging/user/games" "$staging/entry/games"
        chmod -R a-w -- "$staging/entry/games"
        run_pack_remove "$pack_entry"
        mv -- "$staging/entry" "$pack_entry"
        run_pack_remove "$staging"
        PACK_EXTRACTED=true
    fi
    exec 9>&-
}

# run_new ROOT NAME: prints a fresh run folder.
run_new() {
    new_dir=$(mktemp -d "$1/runs/$2.XXXXXX")
    chmod 0755 "$new_dir"
    printf '%s\n' "$new_dir"
}

# run_scenario DIR RUNNER TIMEOUT ARG...: runs the runner with the user folder DIR/user, which holds links to the packs of
# run_pack. Its output goes to DIR/out and DIR/err. Returns the exit code, or 1 for a run that printed a refusal.
run_scenario() {
    run_dir=$1 run_bin=$2 run_limit=$3
    shift 3
    for arg in "$@"; do
        case $arg in
            --rom | --rom=* | --user-dir | --user-dir=*) run_die "a run takes no $arg: it reads the shared packs" ;;
        esac
    done
    mkdir -p "$run_dir/user"
    (cd "$PACK_GAMES" && find . -type f -name '*.pk3') | while IFS= read -r rel; do
        mkdir -p "$run_dir/user/games/$(dirname -- "$rel")"
        ln -s -- "$PACK_GAMES/$rel" "$run_dir/user/games/$rel"
    done
    run_rc=0
    SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy timeout "$run_limit" "$run_bin" --user-dir "$run_dir/user" "$@" \
        > "$run_dir/out" 2> "$run_dir/err" || run_rc=$?
    if [ "$run_rc" -eq 0 ] && grep -Eq "$RUN_REFUSALS" "$run_dir/out" "$run_dir/err"; then run_rc=1; fi
    return "$run_rc"
}
