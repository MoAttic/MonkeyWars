# SPDX-License-Identifier: GPL-3.0-or-later
# The sources of the renderer slice, one list for the one rw_renderer target. The window and video bound unit is kept
# apart so a test of the host links no window.
set(RW_RENDERER_SOURCES
    code/renderer/r_composite.c
    code/renderer/r_decals.c
    code/renderer/r_draw.c
    code/renderer/r_font.c
    code/renderer/r_framequeue.c
    code/renderer/r_glyph.c
    code/renderer/r_host.c
    code/renderer/r_hud.c
    code/renderer/r_imagecache.c
    code/renderer/r_interp.c
    code/renderer/r_lava_lights.c
    code/renderer/r_level_hang.c
    code/renderer/r_level_light.c
    code/renderer/r_lights.c
    code/renderer/r_lip.c
    code/renderer/r_main.c
    code/renderer/r_model.c
    code/renderer/r_outline.c
    code/renderer/r_particle_lights.c
    code/renderer/r_plugin.c
    code/renderer/r_present.c
    code/renderer/r_prop_glow.c
    code/renderer/r_prop_lights.c
    code/renderer/r_rig.c
    code/renderer/r_shots.c
    code/renderer/r_smoke.c
    code/renderer/r_smp.c
    code/renderer/r_world.c
)
set(RW_RENDERER_PLATFORM_SOURCES
    code/renderer/r_host_sys.c
)
