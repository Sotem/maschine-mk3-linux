// patterns.hpp - rainbow LED screensaver patterns.
// Each pattern is a pure function of time (seconds) producing a full LED
// state; hues are mapped to the nearest entry of the discrete palette via
// the hue wheel in model/led_state.hpp.
#pragma once

#include <string>
#include "../device/hid_device.hpp"

namespace mk3 {

enum class pattern { ripple, wave, sparkle, snake };

// Parse a pattern name; returns false if unknown.
bool parse_pattern(const std::string& name, pattern& out);
const char* pattern_name(pattern p);

// Render a pattern at time t (seconds) into `out`.
void render_pattern(pattern p, double t, led_state& out);

} // namespace mk3
