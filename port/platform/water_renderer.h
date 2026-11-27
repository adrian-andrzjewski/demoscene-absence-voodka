#ifndef VOODKA_WATER_RENDERER_H
#define VOODKA_WATER_RENDERER_H

#include "water_types.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t vk_water_render_commands(const VoodkaWaterSurfaceCommandV1* commands,
                                  uint32_t command_count,
                                  uint8_t* indexed_frame,
                                  uint16_t* working_color,
                                  uint32_t frame_width,
                                  uint32_t frame_height,
                                  uint32_t frame_pitch,
                                  uint32_t raster_scale,
                                  const uint8_t palette_rgb6[768],
                                  uint64_t palette_epoch);

#ifdef __cplusplus
}
#endif

#endif
