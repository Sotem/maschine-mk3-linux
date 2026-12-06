// driver_iface.hpp - mk3-gui side of the mk3 kernel driver's sysfs
// interface: config pushes, LED state polling, idle age, and the
// screensaver LED override/frame path.
#pragma once

#include <string>
#include "../device/hid_device.hpp"
#include "../model/config.hpp"

namespace mk3 {

class driver_iface {
public:
    // base defaults to the misc device sysfs dir; overridable for tests.
    explicit driver_iface(std::string base = "/sys/class/misc/mk3");

    // true when the driver exposes its attributes (module loaded + probed)
    bool available() const;

    // push the whole configuration (atomic swap in the driver)
    bool push_config(const config& cfg);

    // poll the driver-resolved LED state (62 r80 + 41 r81 bytes)
    bool read_led_state(led_state& leds);

    // ms since the last decoded input event
    long idle_ms();

    // screensaver override: while held, frames written via write_frame()
    // go to the hardware instead of the config-rendered state
    bool set_override(bool on);
    bool write_frame(const led_state& frame);

    const std::string& base() const { return base_; }

private:
    std::string base_;
};

} // namespace mk3
