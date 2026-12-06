// mapper.hpp - translates decoded HID surface events into ALSA sequencer
// messages using the user config (per-control note/CC, channel, curve).
#pragma once

#include <cstdint>
#include "../device/alsa_seq.hpp"
#include "../device/mk3.hpp"
#include "../model/config.hpp"
#include "mk3-core/mk3_cfg.h"

namespace mk3 {

class mapper {
public:
    explicit mapper(const config& cfg);

    // Pad strike (report 0x02 first report, velocity in low 5 bits).
    msg pad_strike(int pad, uint8_t v5) const;
    // Pad release.
    msg pad_release(int pad) const;
    // Pad held pressure (4-bit nibble) -> channel pressure value 0-127.
    uint8_t pad_pressure(uint8_t nibble) const;
    // Button bit down/up -> CC 127/0.
    msg button(int bit, bool down) const;
    // Knob absolute 0..999 -> CC value.
    msg knob(int knob_index, uint16_t value) const;
    // Touch strip position 0..1024 -> CC value.
    msg strip(uint16_t pos1024) const;
    // 4D-encoder rotation delta -> relative CC ticks.
    msg wheel(int delta_ticks) const;

    // Resolve the control for a button bit (bit >= 0), or nullptr.
    static const control* control_for_bit(int bit);

private:
    const config& cfg_;
    struct mk3_cfg_blob blob_;
};

} // namespace mk3
