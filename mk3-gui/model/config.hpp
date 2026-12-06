// config.hpp - mk3-gui configuration model + JSON persistence.
// Loaded from ~/.config/mk3-gui/config.json at startup; written only on
// explicit Save. Defaults replicate the verified mk3d mapping.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "../device/mk3.hpp"
#include "layout.hpp"
#include "mk3-core/mk3_cfg.h"

namespace mk3 {

// Field lists: the single source of truth for what gets persisted. Every
// name listed here is written by config::save()/control_cfg serialization
// and read back by config::load(), so a setting added to the list is
// saved and restored automatically — no serialization code to update.
#define MK3_CONTROL_CFG_FIELDS(X) \
    X(note_or_cc) \
    X(channel) \
    X(led_color) \
    X(led_press_color) \
    X(midi_enabled)

#define MK3_CONFIG_FIELDS(X) \
    X(global_channel) \
    X(curve_p1x) \
    X(curve_p1y) \
    X(curve_p2x) \
    X(curve_p2y) \
    X(base_led_color) \
    X(strip_gradient) \
    X(strip_led_left) \
    X(strip_led_right) \
    X(idle_minutes) \
    X(screensaver_fps) \
    X(patterns)

// Per-control overrides; -1 means "inherit the global/base value".
struct control_cfg {
    int note_or_cc = -1;       // pads: MIDI note; others: CC number
    int channel = -1;          // -1 = global channel
    int led_color = -1;        // palette index, -1 = base color
    int led_press_color = -1;  // palette index while held, -1 = same as led_color
    bool midi_enabled = true;  // false = evdev/shortcut only, no MIDI
    // NAV_ENCODER ring LEDs, one per direction (slots 58-61):
    // 0=up, 1=left, 2=right, 3=down; -1 = base color
    int led_dir[4] = {-1, -1, -1, -1};
};

struct config {
    int global_channel = 0;          // 0-15 (MIDI channels 1-16)
    // velocity/pressure response bezier, control points 0..1; the linear
    // default is p1=(1/3,1/3), p2=(2/3,2/3) (see mk3-core/curve.h)
    double curve_p1x = 1.0 / 3.0;
    double curve_p1y = 1.0 / 3.0;
    double curve_p2x = 2.0 / 3.0;
    double curve_p2y = 2.0 / 3.0;
    uint8_t base_led_color = COLOR_BLUE;
    int strip_gradient = 100;        // 0-100% of the 25 strip LEDs lit from the left
    int strip_led_left = -1;         // strip gradient start color, -1 = base color
    int strip_led_right = -1;        // strip gradient end color, -1 = base color
    int idle_minutes = 5;            // screensaver inactivity timeout
    int screensaver_fps = 25;        // screensaver animation frame rate, clamped 1-60
    std::vector<std::string> patterns = {"ripple", "wave", "sparkle", "snake"};
    std::map<std::string, control_cfg> controls;  // keyed by control name

    control_cfg& ctrl(const std::string& name);
    const control_cfg* ctrl(const std::string& name) const;

    // Default note/CC for a control (delegates to the shared mk3_core
    // mapping, which the kernel driver uses as well).
    static int default_note_or_cc(const control& c);

    // Convert to the shared driver blob: globals + one entry per control,
    // resolved against the shared control table (unset controls inherit).
    struct mk3_cfg_blob to_blob() const;

    static std::string default_path();  // ~/.config/mk3-gui/config.json
    bool load(const std::string& path);
    bool save(const std::string& path) const;
};

} // namespace mk3
