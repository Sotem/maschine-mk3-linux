// engine.hpp - idle screensaver: activates when the kernel driver reports
// the device idle, cycles the selected patterns at the configured fps, and
// stops on input. Supports live preview of the patterns.
#pragma once

#include <string>
#include <vector>
#include "../device/hid_device.hpp"
#include "../model/config.hpp"
#include "patterns.hpp"

namespace mk3 {

class screensaver_engine {
public:
    explicit screensaver_engine(const config& cfg) : cfg_(&cfg) {}

    // Deactivates the screensaver/preview (called on fresh device input or
    // when a preview window closes).
    void notify_input();

    // Advance time with the driver-reported idle age in ms; renders + returns
    // true if the screensaver (or preview) owns the LEDs this frame (the
    // caller streams `frame` to the driver's override).
    bool tick(led_state& frame, long idle_ms);

    // Live preview of the configured patterns, rendered by tick() regardless
    // of idle state. Stopped by stop_preview() (e.g. dialog closed) or any
    // device input.
    void start_preview();
    void stop_preview();

    bool active() const { return active_; }
    bool previewing() const { return previewing_; }
    void set_config(const config& cfg) { cfg_ = &cfg; }

private:
    const config* cfg_;
    bool active_ = false;
    bool previewing_ = false;
    size_t pattern_idx_ = 0;
    double pattern_start_ = 0.0;

    static double now_s();
};

} // namespace mk3
