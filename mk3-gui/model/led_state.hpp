// led_state.hpp - C++ wrappers over the shared mk3_core LED model, plus
// config -> blob conversion for the resolver. The shared implementation is
// compiled into the kernel driver too, so hardware and on-screen rendering
// cannot drift.
#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include "../device/hid_device.hpp"
#include "../device/mk3.hpp"
#include "config.hpp"
#include "layout.hpp"
#include "mk3-core/led_render.h"
#include "mk3-core/palette.h"

namespace mk3 {

// Approximate RGB for each palette index (for GUI swatches and hue matching).
using rgb = mk3_rgb;
inline rgb palette_rgb(uint8_t idx) { return mk3_palette_rgb(idx); }

// Nearest palette index for a hue in degrees (rainbow approximation).
inline uint8_t nearest_palette_hue(float hue_deg)
{
    return mk3_nearest_palette_hue(hue_deg);
}

// Nearest palette index for an RGB color (used for strip gradient blends).
inline uint8_t nearest_palette_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return mk3_nearest_palette_rgb(r, g, b);
}

// Dim/non-dim variants of a palette color (idempotent).
inline uint8_t dim_palette_variant(uint8_t c) { return mk3_dim_variant(c); }
inline uint8_t bright_palette_variant(uint8_t c) { return mk3_bright_variant(c); }

// Resolve the full LED state from config + currently-pressed control names.
// Delegates to mk3_core's mk3_resolve_leds; see led_render.h for semantics
// (pressed colors, dim variants, strip gradient, 3-LED touch marker).
inline led_state resolve_leds(const config& cfg,
                              const std::set<std::string>& pressed = {},
                              bool dim_color_leds = true,
                              int strip_touch = -1)
{
    struct mk3_cfg_blob blob = cfg.to_blob();
    uint8_t bmp[(MK3_CONTROL_COUNT + 7) / 8] = {0};
    for (const auto& name : pressed) {
        int i = mk3_control_index(name.c_str());
        if (i >= 0)
            bmp[i / 8] |= (uint8_t)(1u << (i % 8));
    }
    struct mk3_led_state core{};
    mk3_resolve_leds(&blob, bmp, dim_color_leds ? 1 : 0, strip_touch, &core);
    led_state leds{};
    std::copy(std::begin(core.r80), std::end(core.r80), leds.r80.begin());
    std::copy(std::begin(core.r81), std::end(core.r81), leds.r81.begin());
    return leds;
}

} // namespace mk3
