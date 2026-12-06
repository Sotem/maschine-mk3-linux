// engine.cpp - idle activation (driver-reported), pattern cycling, preview.
#include "engine.hpp"

#include <chrono>

namespace mk3 {

double screensaver_engine::now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

void screensaver_engine::notify_input()
{
    if (active_ || previewing_) {
        active_ = false;
        previewing_ = false;
    }
}

void screensaver_engine::start_preview()
{
    previewing_ = true;
    pattern_idx_ = 0;
    pattern_start_ = now_s();
}

void screensaver_engine::stop_preview()
{
    notify_input();
}

bool screensaver_engine::tick(led_state& frame, long idle_ms)
{
    double t = now_s();
    long timeout_ms = (long)cfg_->idle_minutes * 60000;

    if (!previewing_) {
        /* input deactivates: the driver resets its idle age on any event */
        if (active_ && idle_ms >= 0 && idle_ms < timeout_ms)
            active_ = false;
        if (!active_) {
            if (idle_ms >= timeout_ms) {
                active_ = true;
                pattern_idx_ = 0;
                pattern_start_ = t;
            } else {
                return false;
            }
        }
    }

    /* cycle patterns every 8 seconds through the configured list */
    if (cfg_->patterns.empty())
        return false;
    if (t - pattern_start_ >= 8.0) {
        pattern_start_ = t;
        pattern_idx_ = (pattern_idx_ + 1) % cfg_->patterns.size();
    }
    pattern p;
    if (!parse_pattern(cfg_->patterns[pattern_idx_], p))
        p = pattern::wave;
    render_pattern(p, t - pattern_start_, frame);
    return true;
}

} // namespace mk3
