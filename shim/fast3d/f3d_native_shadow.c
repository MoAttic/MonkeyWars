// SPDX-License-Identifier: GPL-3.0-or-later
#include "f3d_native_shadow.h"

#include "f3d_native_preset21.h"
#include "framebuffer.h"
#include "primitive.h"
#include "rsp.h"
#include "sr.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

enum { BaseRamBytes = 4 << 20, ExpandedRamBytes = 8 << 20 };

typedef struct RasterReplay {
    uint32_t spmem[2048], sp[8], dp[8], pc, intr;
    sr_context *rdp;
    const N64cRasterShadowSink *sink;
    N64cShadowState request;
    uint32_t mode_h, mode_l, combine_h, combine_l, rectangle[4];
    uint32_t previous_read, previous_draw;
    uint32_t span_end_read, recorded_draw, recorded_row;
    uint32_t ram_mask;
    bool matching_rectangle, observed_read, failed;
} RasterReplay;

static RasterReplay *active;

static void process_rdp(void)
{
    if (!active->failed && sr_process_rdp_list(active->rdp) != SR_OK) active->failed = true;
    sr_flush(active->rdp);
    if (active->failed) active->dp[2] = active->dp[1];
}

static void noop(void) {}

uint32_t n64c_shadow_ram_mask(void) { return active->ram_mask; }

int n64c_raster_shadow(const N64cGfxMem *mem, uint32_t dl, uint32_t task_address, const N64cShadowState *request,
                       const N64cRasterShadowSink *sink)
{
    if (!request || !mem->base || (mem->mask != BaseRamBytes - 1 && mem->mask != ExpandedRamBytes - 1) || mem->replay ||
        task_address > mem->mask - 63 || (task_address & 3)) return 0;
    const uint32_t ram_bytes = mem->mask + 1;
    RasterReplay replay = {.sink = sink, .request = *request, .ram_mask = mem->mask};
    uint32_t *task = replay.spmem + 0xfc0 / 4;
    memcpy(task, mem->base + task_address, 64);
    if (task[0] != 1 || task[3] == 0 || task[3] > 4096 || task[12] != dl) return 0;
    for (unsigned i = 2; i < 16; i += 2) task[i] &= mem->mask;
    task[11] &= mem->mask;
    if (task[2] > ram_bytes - task[3]) return 0;

    uint8_t *ram = malloc(ram_bytes);
    if (!ram) return 0;
    N64cDlStats stats;
    if (!n64c_dl_copy_rsp_ram(mem, dl, ram, ram_bytes, &stats)) {
        free(ram);
        return 0;
    }
    memcpy(replay.spmem + 1024, ram + task[2], task[3]);
    const sr_host_interface host = {
        .scale = 1, .workers = 1,
        .rdram = ram, .rdram_size = ram_bytes, .dmem = (uint8_t *)replay.spmem,
        .dp_regs = {replay.dp, replay.dp + 1, replay.dp + 2, replay.dp + 3,
                    replay.dp + 4, replay.dp + 5, replay.dp + 6, replay.dp + 7},
        .mi_intr_reg = &replay.intr,
    };
    replay.rdp = sr_create(&host);
    if (!replay.rdp) {
        free(ram);
        return 0;
    }
    const RSP_INFO rsp = {
        .MemoryBswaped = 1, .RDRAM = ram, .DMEM = host.dmem, .IMEM = (uint8_t *)(replay.spmem + 1024),
        .MI_INTR_REG = &replay.intr, .SP_MEM_ADDR_REG = replay.sp, .SP_DRAM_ADDR_REG = replay.sp + 1,
        .SP_RD_LEN_REG = replay.sp + 2, .SP_WR_LEN_REG = replay.sp + 3, .SP_STATUS_REG = replay.sp + 4,
        .SP_DMA_FULL_REG = replay.sp + 5, .SP_DMA_BUSY_REG = replay.sp + 6, .SP_SEMAPHORE_REG = replay.sp + 7,
        .SP_PC_REG = &replay.pc, .DPC_START_REG = replay.dp, .DPC_END_REG = replay.dp + 1,
        .DPC_CURRENT_REG = replay.dp + 2, .DPC_STATUS_REG = replay.dp + 3, .DPC_CLOCK_REG = replay.dp + 4,
        .DPC_BUFBUSY_REG = replay.dp + 5, .DPC_PIPEBUSY_REG = replay.dp + 6, .DPC_TMEM_REG = replay.dp + 7,
        .CheckInterrupts = noop, .ProcessRdpList = process_rdp,
    };
    active = &replay;
    InitiateRSP(rsp, NULL);
    replay.dp[0] = replay.dp[1] = replay.dp[2] = 0;
    replay.pc = 0;
    replay.sp[4] = 0x40;
    DoRspCycles(1);
    sr_destroy(replay.rdp);
    active = NULL;
    free(ram);
    return (replay.sp[4] & 2) && !replay.failed;
}

void n64c_shadow_command(const rdp_command *cmd, const rdp_state *state)
{
    if (cmd->id == RDP_CMD_SET_OTHER_MODES) {
        active->mode_h = cmd->words[0] & 0xffffff;
        active->mode_l = cmd->words[1];
    }
    if (cmd->id == RDP_CMD_SET_COMBINE) {
        active->combine_h = cmd->words[0] & 0xffffff;
        active->combine_l = cmd->words[1];
    }
    active->matching_rectangle = cmd->id == RDP_CMD_TEXTURE_RECTANGLE && cmd->word_count == 4 &&
        active->mode_h >> 4 == active->request.mode_h_high && active->mode_l == active->request.mode_l &&
        active->combine_h == active->request.combine_h && active->combine_l == active->request.combine_l &&
        !state->scissor_field &&
        state->color_image.address != state->depth_image_address;
    if (active->matching_rectangle) memcpy(active->rectangle, cmd->words, sizeof active->rectangle);
}

static uint32_t rgba(rdp_color color, unsigned alpha)
{
    return (uint32_t)color.r << 24 | (uint32_t)color.g << 16 | (uint32_t)color.b << 8 | alpha;
}

uint16_t n64c_shadow_pixel(const rdp_primitive_state *primitive, unsigned x, unsigned y, rdp_color source,
                           rdp_memory_pixel destination, rdp_memory_pixel next, bool guarded, bool image_read)
{
    const uint32_t draw = primitive->color.primitive_counter;
    const uint32_t current = rgba(destination.color, destination.coverage << 5);
    uint16_t output = 0;
    if (guarded && active->matching_rectangle) {
        if (active->failed || !active->observed_read) {
            active->failed = true;
            return 0;
        }
        const bool begin = draw != active->recorded_draw;
        const bool span_head = begin || y != active->recorded_row;
        // The rightmost raster read can have zero write coverage. Carry that
        // read across a row or a clipped rectangle that emitted no reads.
        const uint32_t prior = span_head && active->previous_draw == active->recorded_draw
            ? active->span_end_read : active->previous_read;
        const rdp_image *image = &primitive->framebuffer.color_image;
        if (begin && !active->sink->begin(active->sink->user, image->address, image->width, active->rectangle)) {
            active->failed = true;
            return 0;
        }
        output = active->sink->pixel(active->sink->user, x, y, rgba(source, source.a), prior, current);
        if (!output) active->failed = true;
        active->recorded_draw = draw;
        active->recorded_row = y;
        active->span_end_read = rgba(next.color, next.coverage << 5);
    }
    if (image_read) {
        active->observed_read = true;
        active->previous_draw = draw;
        active->previous_read = current;
    }
    return output;
}
