#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The scene rules of scene_map.sh: what a change picks, the refusals, the plan against earlier captures, and that every
# tracked file under code/ has a rule.
set -eu
case $0 in */*) HERE=${0%/*} ;; *) HERE=. ;; esac
HERE=$(CDPATH='' cd -- "$HERE" && pwd -P)
MAP=$HERE/scene_map.sh
fail() { echo "FAIL: $*" >&2; exit 1; }

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# picks EXPECTED PATH...: the paths pick exactly the expected scenes.
picks() {
    expected=$1; shift
    got=$(printf '%s\n' "$@" | sh "$MAP" files | tr '\n' ' ') || fail "$* is refused"
    [ "${got% }" = "$expected" ] || fail "$* picks '${got% }', not '$expected'"
}
picks 'select_2p select_3p select_4p ready_3p ready_4p' code/ui/screens/select_screens.c
picks 'opt_player opt_av opt_bind opt_game opt_cheats pm_settings' code/ui/screens/options_screens.c
picks 'split_1p_1cam split_2p_horizontal split_2p_vertical split_3p_centre split_3p_quarters split_4p_quad' \
    code/qcommon/com_split.c
picks 'boot' code/ui/screens/title_screens.c code/ui/screens/title_whoosh.c
picks 'weapon_00_warhammer weapon_04_shotgun weapon_08_freeze_gun' code/game/src/WEAPONS/a.c
picks '' code/ui/tests/test_ui_text.c docs/Building.md tools/capture/capture.sh README.md

if printf 'code/unmapped/a.c\n' | sh "$MAP" files > /dev/null 2>&1; then fail "a path without a rule is accepted"; fi
if sh "$MAP" plan HEAD HEAD > /dev/null 2>&1 < /dev/null; then fail "a plan without MW_REF is accepted"; fi
if sh "$MAP" scenes HEAD > /dev/null 2>&1; then fail "one commit is accepted"; fi

repo=$tmp/repo
mkdir -p "$repo/code/ui/screens" "$tmp/ref/clips"
git -C "$repo" init -q
git -C "$repo" config user.name test
git -C "$repo" config user.email test@example.invalid
git -C "$repo" config commit.gpgsign false
git -C "$repo" commit -q --allow-empty -m base
echo a > "$repo/code/ui/screens/select_screens.c"
echo a > "$repo/code/ui/screens/title_screens.c"
git -C "$repo" add code
git -C "$repo" commit -q -m change
echo clip > "$tmp/ref/clips/boot.mp4"
plan=$(cd "$repo" && MW_REF=$tmp/ref sh "$MAP" plan HEAD~1 HEAD) || fail "the plan is refused"
tab=$(printf '\t')
printf '%s\n' "$plan" | grep -qx "boot${tab}before${tab}capture.sh" || fail "a scene with an earlier clip is not 'before'"
printf '%s\n' "$plan" | grep -qx "select_2p${tab}new${tab}capture.sh" || fail "a scene without an earlier clip is not 'new'"
printf '%s\n' "$plan" | grep -qx "select_3p${tab}new${tab}manual" || fail "a scene capture.sh does not record is not 'manual'"
[ "$(cd "$repo" && sh "$MAP" scenes HEAD HEAD)" = '' ] || fail "no change picks a scene"
if (cd "$repo" && sh "$MAP" scenes no_such_commit HEAD > /dev/null 2>&1); then fail "an unknown commit is accepted"; fi

git -C "$HERE/../.." ls-files code > "$tmp/tracked"
[ -s "$tmp/tracked" ] || fail "no tracked file under code/"
sh "$MAP" files < "$tmp/tracked" > "$tmp/all" || fail "a tracked file has no rule"
# capture.sh records the splits, flyovers and weapons. The menu scenes are recorded by hand.
known=" $(sh "$HERE/capture.sh" list | tr '\n' ' ')boot create stats quickmatch quickmatch_results split_3p_quarters "
known="$known$(printf 'opt_%s ' player av bind game cheats)$(printf 'pm_%s ' bind botconfig devices game player quit)"
known="$known$(printf 'pm_%s ' quit_yes results settings skip skip_no)$(printf 'select_%sp ' 2 3 4)ready_3p ready_4p "
known="$known$(printf 'trials_%s ' 2p create pak)"
# The weapon scenes of the earlier captures carry no detail level in their names.
known="${known}weapon_00_warhammer weapon_04_shotgun weapon_08_freeze_gun weapon_09_flare_gun "
while IFS= read -r name; do
    case "$known" in *" $name "*) ;; *) fail "the rules name an unknown scene: $name" ;; esac
done < "$tmp/all"
echo "scene map: ok"
