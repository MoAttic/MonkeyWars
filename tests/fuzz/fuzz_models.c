/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The models, pictures and animations of a pack. */
#include <stdlib.h>

#include "assets/anim_clip.h"
#include "assets/model_events.h"
#include "assets/pack_model.h"
#include "assets/pack_png.h"
#include "fuzz.h"
#include "motech/status.h"
#include "qcommon/com_json.h"
#include "readers.h"

static const char *read_model(const uint8_t *bytes, size_t size) {
    Pack_Model model;
    if (Pack_ModelLoadBytes(bytes, size, "fuzz", &model) == MOTECH_OK) {
        Pack_ModelFree(&model);
    }
    return nullptr;
}

static const char *read_level(const uint8_t *bytes, size_t size) {
    char why[256] = "";
    Pack_Model *models = nullptr;
    uint32_t count = 0;
    Com_Json *document = nullptr;
    if (Pack_ModelLoadLevel(bytes, size, &models, &count, &document, why, sizeof why) != MOTECH_OK) {
        return Fuzz_Promise(models == nullptr && count == 0, "a refused level holds no model");
    }
    for (uint32_t i = 0; i < count; i++) {
        Pack_ModelFree(&models[i]);
    }
    free(models);
    Com_JsonFree(document);
    return nullptr;
}

static const char *read_picture(const uint8_t *bytes, size_t size) {
    Pack_Image image;
    const bool read = Pack_PngDecode(bytes, size, &image) == MOTECH_OK;
    const bool whole = image.rgba != nullptr;
    Pack_ImageFree(&image);
    return Fuzz_Promise(read == whole, "a picture that was read has pixels and a refused one has none");
}

static const char *read_clip(const uint8_t *bytes, size_t size, Pack_AnimByteOrder order) {
    Pack_AnimStatus status = PACK_ANIM_OK;
    Pack_AnimClip *clip = pack_anim_clip_decode(bytes, size, order, &status);
    const bool read = clip != nullptr;
    pack_anim_clip_free(clip);
    Pack_AnimObjectInfo info;
    (void)pack_anim_object_info_decode(bytes, size, order, &info);
    if (read != (status == PACK_ANIM_OK)) {
        return "the status tells whether a clip was read";
    }
    return Fuzz_Promise(pack_anim_live_blocks() == 0, "a freed clip holds no block");
}

static const char *read_cartridge_clip(const uint8_t *bytes, size_t size) {
    return read_clip(bytes, size, PACK_ANIM_ORDER_BIG);
}

static const char *read_resident_clip(const uint8_t *bytes, size_t size) {
    return read_clip(bytes, size, PACK_ANIM_ORDER_HOST);
}

static const char *read_events(const uint8_t *bytes, size_t size) {
    void *repaired = nullptr;
    size_t length = 0;
    const char *why = nullptr;
    const bool read = pack_model_events_repair(bytes, size, &repaired, &length, nullptr, &why) == 0;
    const bool whole = repaired != nullptr;
    free(repaired);
    return Fuzz_Promise(read == whole, "a repair gives a pack and a refusal none");
}

static const char *parse(const uint8_t *bytes, size_t size) {
    static const FuzzReader readers[] = {read_model,          read_level,         read_picture,
                                         read_cartridge_clip, read_resident_clip, read_events};
    return Fuzz_Read(readers, sizeof readers / sizeof readers[0], bytes, size);
}

static const MoTechFuzzParser PARSER = {.parse = parse};
const MoTechFuzzTarget motech_fuzz_target = {.parser = &PARSER};
