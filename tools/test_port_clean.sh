#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Keep port audit findings closed: no fake #line in shim/, no retired Fast3D/UI hacks,
# clean edition split (I9), single frame pacing (B10), and no host Controls overlay.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)
fail=0
bad() { printf 'FAIL %s\n' "$*" >&2; fail=1; }

# R21/I9/B10: no #line directives in shim/.
hits=$(find "$ROOT/shim" -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.inc' \) -print0 |
    xargs -0 grep -En '^[[:space:]]*#[[:space:]]*line[[:space:]]+[0-9]+' || true)
[ -z "$hits" ] || bad "fake #line directive in shim/: $hits"

# R22: no retired hacks in shim/fast3d.
for tok in kNativeUiRetiredFast3dMenuHacks MenuOptionsLeftSideblock N64C_REPLAY_INHERITED_SURFACE \
    N64C_REPLAY_GAME_SURFACE '(void)same_topology'; do
    if grep -RqF -- "$tok" "$ROOT/shim/fast3d"; then
        bad "R22: $tok is back in shim/fast3d"
    fi
done

# O19: native options cleanup.
for tok in OPT_LABEL_EDGE options_center_columns label_edge; do
    if grep -Fq "$tok" "$ROOT"/code/ui/native_options*; then
        bad "O19: $tok is back in native_options"
    fi
done
[ "$(grep -Fh 'room += 2 * sizeof(OptImage)' "$ROOT"/code/ui/native_options* | wc -l | tr -d '[:space:]')" -eq 1 ] ||
    bad "O19: room += 2 * sizeof(OptImage) count != 1"
[ "$(grep -Fh '.measure = configure_measure_panel_width' "$ROOT"/code/ui/native_options* | wc -l | tr -d '[:space:]')" -eq 1 ] ||
    bad "O19: configure_measure_panel_width registration count != 1"
if grep -Fq 'configure_measure_panel_width(sample_cap' "$ROOT"/code/ui/native_options*; then
    bad "O19: stray configure_measure_panel_width(sample_cap"
fi
if grep -Fq 'GAME_SKIP_INTRO_ROW' "$ROOT"/code/ui/native_options*; then
    bad "O19: the unread GAME_SKIP_INTRO_ROW is back in native_options"
fi

# Menu, prompt and input leftovers of the second audit (G4, G16, N8, N9, R1, I8, I14).
menu_hack() { # file, fixed text, finding
    if grep -Fq -- "$2" "$ROOT/$1"; then bad "$3: '$2' is back in $1"; fi
}
menu_hack code/game/src/MENU/ITEMS/PLAYER/PLAYER_DRAWPULSINGMENUSPRITE.c 'spriteResource == 0x12D' G4
menu_hack code/game/src/MENU/ITEMS/PLAYER/PLAYER_DRAWPULSINGMENUSPRITE.c '"PRESS ANY BUTTON"' G4
menu_hack code/game/src/UI/SMOS/CONTROLLER/math_controller_events.c 'CONTROLLER_PAK_SCREEN' G16
menu_hack code/game/src/FRONTEND/WIDGET/WIDGET_DRAWTEXTWIDGET.c 'memcmp(text, "BUTTON"' N8
menu_hack code/game/src/FRONTEND/MENU_CHOICE/FRONTEND_DISPATCHPLAYMODEEVENT.c 'TAIL_TICKS' N9
menu_hack shim/fast3d/f3d_pak_wide.h 'kPakMenuOwner' R1
menu_hack shim/fast3d/f3d_pak_wide.h 'y >= 200.0f' R1
menu_hack shim/input/n64c_binds.c 'int s = 4;' I8
menu_hack shim/input/n64c_padproc.h 'percent == 24' I14
menu_hack shim/input/n64c_padproc.h 'percent == 50' I14

# R21: frame layer reads no debug switch; HUD owns movie frame rate.
if grep -Eq 'n64c_debug|N64cDebug' "$ROOT/shim/fast3d/f3d_frame_layer.cpp"; then
    bad "R21: f3d_frame_layer.cpp reads a debug switch"
fi
grep -Fq 'n64c_hud_frame_rate_for' "$ROOT/code/ui/n64c_menu_native.c" ||
    bad "R21: HUD no longer owns movie frame rate"

# R14: shim/render contains only the 39 live files (native_glyph, native_host, native_interp, native_list, native_markers, native_overlay_text, native_present, native_shadow, native_ui and native_sprite seams), and retired symbols stay gone.
render_files=$(ls "$ROOT/shim/render" | LC_ALL=C sort | tr '\n' ' ')
[ "$render_files" = "native_2d_enhance.h native_bind_caps.c native_bind_caps.h native_display.h native_extract.c native_extract.h native_glyph.c native_glyph.h native_host.c native_host.h native_host_sys.c native_interp.c native_interp.h native_item_place.h native_list.c native_list.h native_markers.c native_markers.h native_overlay_text.c native_overlay_text.h native_place.h native_present.c native_present.h native_render.c native_render.h native_report.h native_shadow.c native_shadow.h native_sky.c native_sky.h native_sky_data.h native_sprite.h native_texture.c native_texture.h native_ui.c native_ui.h native_ui_live.h native_ui_place.h native_widescreen.h " ] ||
    bad "R14: unexpected shim/render contents: $render_files"
for tok in n64c_native_ui_commit_frame n64c_native_ui_latch_frame n64c_native_ui_submit_ \
    n64c_ui_emit_hud n64c_native_scene_ n64c_texcache_ compose_native_ui; do
    if find "$ROOT/shim" "$ROOT/code/ui" "$ROOT/code/sys" "$ROOT/code/game/src" -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' \) -print0 |
        xargs -0 grep -Fq "$tok"; then
        bad "R14: $tok is back"
    fi
done

# R16: banned files and tokens stay gone.
for gone in shim/fast3d/f3d_menu_motion.h shim/n64c_controls.c shim/n64c_controls.h \
    shim/fast3d/f3d_controls_overlay.cpp shim/fast3d/f3d_controls_overlay.h shim/tests/test_controls_overlay.cpp; do
    [ ! -e "$ROOT/$gone" ] || bad "banned file is back: $gone"
done
for tok in MenuMotion MenuTween MenuDifferences MenuSignature smooth_transitions; do
    if find "$ROOT/shim" -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' \) -print0 |
        xargs -0 grep -Fq "$tok"; then
        bad "R16: $tok is back in shim/"
    fi
done

# I9: unified native n64c_input and n64c_menu units (no retired oracle units).
for gone in shim/input/n64c_input_oracle.c code/ui/n64c_menu_oracle.c; do
    [ ! -e "$ROOT/$gone" ] || bad "I9: retired oracle unit is back: $gone"
done
for pair in "shim/input:n64c_input" "code/ui:n64c_menu"; do
    folder=${pair%%:*}
    stem=${pair#*:}
    hooks=$(grep -Eo "${stem}_ed_[A-Za-z0-9_]+\(" "$ROOT/$folder/${stem}_edition.h" | sed 's/($//' | LC_ALL=C sort -u)
    hcount=$(printf '%s\n' "$hooks" | grep -c .)
    [ "$hcount" -ge 10 ] || bad "I9: ${stem}_edition.h declares only $hcount hooks"
    for h in $hooks; do
        grep -Eq "${h}\(" "$ROOT/$folder/${stem}_native.c" || bad "I9: ${stem}_native.c missing $h"
    done
done
[ -f "$ROOT/shim/input/n64c_input_native.c" ] || bad "I9: missing shim/input/n64c_input_native.c"
[ -f "$ROOT/code/ui/n64c_menu_native.c" ] || bad "I9: missing code/ui/n64c_menu_native.c"

# B10: single frame pacing in shim/boot/frame.c (and no per-tick GL context unbind ping-pong).
frame="$ROOT/shim/boot/frame.c"
for tok in fixed_gap last_flip have_flip render_pacer_unbind; do
    if grep -Fq "$tok" "$frame"; then
        bad "B10: $tok is back in frame.c"
    fi
done
for fn in flip_vi present unlock_configure unlock_rate_setup unlock_commit flip_interpolated \
    present_decoupled render_pacer_reset sleep_ns wait_swap menu_boost_sync; do
    cnt=$(grep -Ec "^(static )?(int|void|long long) ${fn}\(" "$frame")
    [ "$cnt" -eq 1 ] || bad "B10: $fn defined $cnt times in frame.c"
done

[ "$fail" -eq 0 ] || exit 1
echo "port clean: ok"
