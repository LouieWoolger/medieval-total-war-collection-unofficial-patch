#ifndef MTW_PARTICLE_NORMALIZATION_H
#define MTW_PARTICLE_NORMALIZATION_H

#include <stdint.h>

enum {
    MTW_IMPACT_SMOKE_TYPE = 8,
    MTW_PARTICLE_POSITION_FIELDS = 3,
    MTW_PARTICLE_DELTA_FIELDS = 5
};
static __inline unsigned int mtw_first_normalized_particle_field(uint32_t type) {
    if (type <= 1u) {
        return 0u;
    }
    /* Type 8 impact smoke has a fixed origin and frame-dependent growth. */
    return type == MTW_IMPACT_SMOKE_TYPE ? MTW_PARTICLE_POSITION_FIELDS : MTW_PARTICLE_DELTA_FIELDS;
}

/*
 * Native frame time includes work on the full viewport. The draw-work
 * estimate was calibrated at 2560x1440. Matched native/R297 replay timing
 * measures a 5.410 ms gray-smoke reference offset at 640x480, with the
 * area relationship verified at 1280x720 and 1920x1080. Keep the existing
 * anchor and the shared reference for movement particles.
 */
static __inline uint32_t mtw_impact_smoke_reference_us(uint32_t reference_us,
                                                       uint32_t width,
                                                       uint32_t height) {
    const uint32_t anchor_pixels = 2560u * 1440u;
    const uint32_t calibration_pixels = 640u * 480u;
    const uint32_t pixel_range = anchor_pixels - calibration_pixels;
    const uint64_t pixels = (uint64_t)width * height;
    uint32_t adjustment_us;

    if (width < 640u || height < 480u || pixels >= anchor_pixels) {
        return reference_us;
    }
    adjustment_us = (uint32_t)(((anchor_pixels - pixels) * 5410u +
                                 pixel_range / 2u) / pixel_range);
    if (reference_us <= 10000u + adjustment_us) {
        return 10000u;
    }
    return reference_us - adjustment_us;
}

/*
 * Convert one frame-dependent game update into the fraction of a native
 * update represented by this loop's elapsed wall time.  The game has already
 * computed `after`; the hook only rescales that one observed delta.
 */
static __inline float mtw_normalize_frame_delta(float before,
                                                float after,
                                                uint32_t elapsed_ms,
                                                float native_step_ms) {
    float scale;

    if (native_step_ms <= 0.0f) {
        return after;
    }
    scale = (float)elapsed_ms / native_step_ms;
    return before + ((after - before) * scale);
}

#endif
