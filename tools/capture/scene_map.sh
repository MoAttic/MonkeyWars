#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Picks the capture scenes a change touches, so only those are recorded before and after it.
#
# Usage: scene_map.sh scenes FROM TO   the scenes the changes between two commits touch, one a line
#        scene_map.sh files            the same for changed paths read from standard input, one a line
#        scene_map.sh plan FROM TO     one line a touched scene: NAME BEFORE RECORDER, tab separated
#
# BEFORE is "before" when MW_REF holds clips/NAME.mp4 and "new" when it does not. RECORDER is "capture.sh" when
# capture.sh records the scene and "manual" when it does not.
#
# Environment:
#   MW_REF   the folder of the earlier captures (required by plan)
#
# A path under code/ that no rule names is an error, so a new source folder gets a rule before it ships unrecorded.
set -eu

case $0 in */*) HERE=${0%/*} ;; *) HERE=. ;; esac

die() { echo "scene_map: $*" >&2; exit 2; }

CORE='boot opt_player opt_av select_2p split_3p_centre'
SPLITS='split_1p_1cam split_2p_horizontal split_2p_vertical split_3p_centre split_3p_quarters split_4p_quad'
OPTIONS='opt_player opt_av opt_bind opt_game opt_cheats pm_settings'
SELECT='select_2p select_3p select_4p ready_3p ready_4p'
PAUSE='pm_bind pm_botconfig pm_devices pm_game pm_player pm_quit pm_quit_yes pm_results pm_settings pm_skip pm_skip_no'
TRIALS='trials_2p trials_create trials_pak'
WEAPONS='weapon_00_warhammer weapon_04_shotgun weapon_08_freeze_gun'

# map_path PATH: adds the scenes of one changed path to $touched. The first rule that matches wins.
map_path() {
    case "$1" in
    */tests/* | *.md | *CMakeLists.txt | *.cmake) ;;
    code/ui/screens/title_* | code/ui/ui_boot.* | code/debug/*) touched="$touched boot" ;;
    code/ui/screens/options_* | code/ui/screens/expansions_* | code/ui/binding_menu.*) touched="$touched $OPTIONS" ;;
    code/ui/screens/select_*) touched="$touched $SELECT" ;;
    code/ui/screens/players_* | code/ui/name_entry.*) touched="$touched opt_player pm_player create" ;;
    code/ui/screens/pak_* | code/input/in_pak* | code/input/in_cpak.* | code/input/in_pfs.*)
        touched="$touched trials_pak trials_create stats" ;;
    code/ui/screens/trial*) touched="$touched $TRIALS" ;;
    code/ui/screens/results_*) touched="$touched quickmatch_results pm_results" ;;
    code/ui/screens/pause_*) touched="$touched $PAUSE" ;;
    code/ui/screens/match_*) touched="$touched quickmatch" ;;
    code/ui/hud.h | code/qcommon/com_split.*) touched="$touched $SPLITS" ;;
    code/ui/*) touched="$touched boot create opt_player opt_av select_2p pm_player" ;;
    code/renderer/r_hud.*) touched="$touched $SPLITS quickmatch" ;;
    code/renderer/r_lights.*) touched="$touched weapon_09_flare_gun flyover_map08_prey" ;;
    code/renderer/r_model.*) touched="$touched weapon_00_warhammer flyover_map00_proving_grounds" ;;
    code/renderer/* | code/sys/* | code/qcommon/* | code/common/*) touched="$touched $CORE" ;;
    code/audio/*) touched="$touched boot quickmatch_results pm_quit_yes" ;;
    code/assets/*) touched="$touched boot opt_av" ;;
    code/modes/*) ;; # runs only in the modes past the four of the cartridge, which no scene records yet
    code/level/*) ;; # runs only for pack arenas, which no scene records
    code/fighter/*) ;; # runs only for pack characters, which no scene records
    code/trials/*) ;; # runs only in a Trials run, which no scene records yet
    code/client/cl_runner* | code/client/cl_update* | code/client/cl_capture.*) ;;
    code/client/*) touched="$touched quickmatch split_1p_1cam" ;;
    code/input/*) touched="$touched opt_bind select_2p" ;;
    code/game/*WEAPON*) touched="$touched $WEAPONS" ;;
    code/game/*FRONTEND* | code/game/*MENU*) touched="$touched boot opt_player select_2p quickmatch" ;;
    code/game/*CAMERA*) touched="$touched flyover_map00_proving_grounds split_3p_centre" ;;
    code/game/*) touched="$touched quickmatch split_3p_centre" ;;
    code/*) die "no rule names $1" ;;
    *) ;;
    esac
}

# print_scenes: reads changed paths and prints each touched scene once, in the order first touched.
print_scenes() {
    touched=''
    while IFS= read -r path; do
        map_path "$path"
    done
    # shellcheck disable=SC2086 # one word a scene
    [ -z "$touched" ] || printf '%s\n' $touched | awk '!seen[$0]++'
}

# changed_scenes FROM TO
changed_scenes() {
    paths=$(git diff --name-only --no-renames "$1" "$2" --) || die "git cannot compare $1 and $2"
    printf '%s\n' "$paths" | print_scenes
}

command=${1:-}
[ "$#" -eq 0 ] || shift
case "$command" in
files)
    [ "$#" -eq 0 ] || die "files reads standard input and takes no argument"
    print_scenes ;;
scenes)
    [ "$#" -eq 2 ] || die "usage: scene_map.sh scenes FROM TO"
    changed_scenes "$1" "$2" ;;
plan)
    [ "$#" -eq 2 ] || die "usage: scene_map.sh plan FROM TO"
    [ -n "${MW_REF:-}" ] && [ -d "$MW_REF/clips" ] || die "MW_REF is no folder of earlier captures"
    names=$(changed_scenes "$1" "$2")
    recorded=$(sh "$HERE/capture.sh" list)
    for name in $names; do
        before=new
        [ ! -s "$MW_REF/clips/$name.mp4" ] || before=before
        recorder=manual
        ! printf '%s\n' "$recorded" | grep -qx "$name" || recorder=capture.sh
        printf '%s\t%s\t%s\n' "$name" "$before" "$recorder"
    done ;;
*) die "usage: scene_map.sh scenes FROM TO | files | plan FROM TO" ;;
esac
