/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shows of the picture (sys_video_show.h).
 */
#include "sys_video_show.h"

#include "motech/status.h"
#include "motech_oled_care.h"
#include "qcommon/com_format.h"
#include "sys_gpu.h"
#include "sys_local.h"

/* The name of the picture among the targets of the device. */
enum { PICTURE = 1 };
/* The HUD is part of the picture, so a show holds no overlay and the filter gets the least room it
 * takes. */
enum { OVERLAY_ROOM = 1 };

static struct {
    const MoTechGpuApi *device; /* with the filters around it, nullptr when nothing is open */
    MoTechOledHealthFilter *oled;
    Sys_OledCare oled_mode; /* the mode in force in the filter */
    SysShowFree free_texture;
    SysShowTexture lent; /* what the device borrows, all zero for nothing */
    bool dropped;        /* the game gave up the lent texture, so the end of the loan frees it */
    uint32_t edge;
} show;

/**
 * Says what the device refused.
 *
 * @param stage The step that failed.
 * @return Always false.
 */
static bool refused(const char *stage) {
    char named[256];
    Com_Text(named, sizeof named, "%s: %s", stage, show.device->error(show.device->self));
    return Sys_VideoFail(named);
}

/**
 * Compares the names of two textures.
 *
 * @param a One texture.
 * @param b The other one.
 * @return True for the same texture.
 */
static bool same_texture(const SysShowTexture *a, const SysShowTexture *b) {
    return a->object == b->object && a->gl_texture == b->gl_texture;
}

/**
 * Says whether the device borrows a texture.
 *
 * @return True when one is lent.
 */
static bool lends(void) {
    return show.lent.object || show.lent.gl_texture;
}

/**
 * Runs one command of the loan.
 *
 * @param command The command.
 * @return The status of the device.
 */
static int run_command(const MoTechGpuCommand *command) {
    const MoTechGpuList list = {
        .table = MOTECH_TABLE_HEADER(MoTechGpuList), .commands = command, .command_count = 1};
    return show.device->replay(show.device->self, &list);
}

/**
 * Ends the loan and frees the texture when the game has given it up.
 *
 * @return True when nothing is lent.
 */
static bool end_loan(void) {
    if (!lends())
        return true;
    const MoTechGpuCommand end = {.kind = MOTECH_GPU_DESTROY_TARGET,
                                  .as.target = {.target = PICTURE}};
    if (run_command(&end) != MOTECH_OK)
        return refused("end the loan of the picture");
    const SysShowTexture ended = show.lent;
    const bool dropped = show.dropped;
    show.lent = (SysShowTexture){0};
    show.dropped = false;
    if (dropped)
        show.free_texture(&ended);
    return true;
}

/**
 * Makes sure that the device borrows the texture.
 *
 * @param texture The texture.
 * @return True when it does.
 */
static bool lend(const SysShowTexture *texture) {
    if (lends() && !show.dropped && same_texture(&show.lent, texture))
        return true;
    if (!end_loan())
        return false;
    const MoTechGpuCommand loan = {.kind = MOTECH_GPU_BORROW_TARGET,
                                   .as.borrow = {.target = PICTURE,
                                                 .width = (int32_t)texture->width,
                                                 .height = (int32_t)texture->height,
                                                 .bottom_up = texture->bottom_up ? 1u : 0u,
                                                 .gl_texture = texture->gl_texture,
                                                 .object = texture->object}};
    if (run_command(&loan) != MOTECH_OK)
        return refused("lend the picture");
    show.lent = *texture;
    return true;
}

/**
 * Puts the chosen mode and the time into the OLED Care filter.
 *
 * @return True when set.
 */
static bool set_filters(void) {
    if (show.oled_mode != sys_oled_care) {
        static const uint32_t modes[] = {[SYS_OLED_CARE_OFF] = MOTECH_OLED_CARE_OFF,
                                         [SYS_OLED_CARE_GENTLE] = MOTECH_OLED_CARE_GENTLE,
                                         [SYS_OLED_CARE_STRONG] = MOTECH_OLED_CARE_STRONG};
        MoTechOledCareConfig config;
        if (motech_oled_care_preset(modes[sys_oled_care], &config) != MOTECH_OK ||
            motech_oled_care_set_config(show.oled, &config) != MOTECH_OK)
            return Sys_VideoFail("set the OLED Care filter");
        show.oled_mode = sys_oled_care;
    }
    return motech_oled_care_set_time(show.oled, Sys_Nanoseconds()) == MOTECH_OK ||
           Sys_VideoFail("set the time of the filter");
}

/**
 * Puts the filters around a device and shows through them from now on.
 *
 * @param device The MoTech device.
 * @param free_texture Frees a texture that was given up.
 * @return True when ready.
 */
bool Sys_ShowOpen(const MoTechGpuApi *device, SysShowFree free_texture) {
    MoTechGpuLimits limits = {.table = MOTECH_TABLE_HEADER(MoTechGpuLimits)};
    if (device->limits(device->self, &limits) != MOTECH_OK)
        return Sys_VideoFail("read the limits of the MoTech device");
    /* Each filter wraps the device before it. The show runs through the last one. */
    MoTechOledHealthFilter *oled = nullptr;
    if (motech_oled_care_create(device, OVERLAY_ROOM, OVERLAY_ROOM, &oled) != MOTECH_OK)
        return Sys_VideoFail("make the OLED Care filter");
    const int32_t edge =
        limits.surface_side < limits.output_side ? limits.surface_side : limits.output_side;
    show = (typeof(show)){.device = motech_oled_care_api(oled),
                          .oled = oled,
                          .oled_mode = SYS_OLED_CARE_OFF, /* a new filter is off */
                          .free_texture = free_texture,
                          .edge = (uint32_t)edge};
    return true;
}

/**
 * Ends the loan and takes the filters away.
 */
void Sys_ShowClose(void) {
    if (!show.device)
        return;
    if (!end_loan() && show.dropped)
        show.free_texture(
            &show.lent); /* it has said why it failed, and the device goes with its loans */
    motech_oled_care_destroy(show.oled);
    show = (typeof(show)){0};
}

/**
 * Gives the longest side that the device shows.
 *
 * @return The side, 0 when nothing is open.
 */
uint32_t Sys_ShowEdge(void) {
    return show.edge;
}

/**
 * Frees a texture, at once or when its loan ends.
 *
 * @param texture The texture.
 */
void Sys_ShowDrop(const SysShowTexture *texture) {
    if (lends() && same_texture(&show.lent, texture))
        show.dropped = true;
    else
        show.free_texture(texture);
}

/**
 * Shows a picture in the window, over black.
 *
 * @param texture The picture.
 * @param window_width Width of the window in pixels.
 * @param window_height Height of the window in pixels.
 * @return True when the device took the show.
 */
bool Sys_Show(const SysShowTexture *texture, uint32_t window_width, uint32_t window_height) {
    Sys_PresentRect place;
    if (!show.device)
        return Sys_VideoFail("show without a MoTech device");
    if (!Sys_PresentFit(texture->width, texture->height, window_width, window_height, &place))
        return Sys_VideoFail("fit the picture into the window");
    if (!lend(texture) || !set_filters())
        return false;
    const bool same = place.width == texture->width && place.height == texture->height;
    const MoTechGpuShow picture = {
        .table = MOTECH_TABLE_HEADER(MoTechGpuShow),
        .target = PICTURE,
        .source = {.width = (int32_t)texture->width, .height = (int32_t)texture->height},
        .dest = {(int32_t)place.x, (int32_t)place.y, (int32_t)place.width, (int32_t)place.height},
        .linear = Sys_ScaleLinear(same, sys_world_smooth) ? 1u : 0u,
        .brightness = 1.0f, /* the scene is drawn with the brightness in it */
        .design_width = (int32_t)place.width,
        .design_height = (int32_t)place.height};
    return show.device->show(show.device->self, &picture) == MOTECH_OK ||
           refused("show the picture");
}
