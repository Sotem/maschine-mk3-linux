// hid_device.hpp - LED state model of the Maschine MK3 as seen by mk3-gui.
// Hardware access lives in the mk3 kernel driver; the GUI renders LED
// frames on screen and pushes them through driver/driver_iface.hpp.
#pragma once

#include <array>
#include <cstdint>
#include "mk3.hpp"

namespace mk3 {

// Full LED state: report 0x80 (62 bytes) + report 0x81 (41 bytes).
struct led_state {
    std::array<uint8_t, 62> r80{};
    std::array<uint8_t, 41> r81{};
};

// LED state helpers.
inline void leds_clear(led_state& leds) { leds = led_state{}; }
inline void led_set(led_state& leds, int index, uint8_t value)
{
    if (index >= 0 && index < 62) leds.r80[index] = value;
}
inline void pad_led_set(led_state& leds, int pad, uint8_t palette)
{
    for (int slot = 0; slot < PAD_COUNT; slot++)
        if (pad_led_slot_order[slot] == pad) {
            leds.r81[PAD_LED_BASE + slot] = palette;
            return;
        }
}
inline void strip_led_set(led_state& leds, int index, uint8_t palette)
{
    if (index >= 0 && index < STRIP_LED_COUNT)
        leds.r81[index] = palette;
}

} // namespace mk3
