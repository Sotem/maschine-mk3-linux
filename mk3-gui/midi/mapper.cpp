// mapper.cpp - HID surface events -> ALSA messages per config.
// Resolves everything through the shared mk3_core blob so the kernel
// driver (which receives the same blob) maps identically.
#include "mapper.hpp"
#include "curve.hpp"
#include "../model/layout.hpp"
#include "mk3-core/mk3_cfg.h"

namespace mk3 {

const control* mapper::control_for_bit(int bit)
{
    for (const auto& c : control_table)
        if (c.bit == bit)
            return &c;
    return nullptr;
}

// one blob per mapper instance; events are human-rate so converting on
// construction is cheaper than caching with invalidation
mapper::mapper(const config& cfg) : cfg_(cfg), blob_(cfg.to_blob()) {}

msg mapper::pad_strike(int pad, uint8_t v5) const
{
    int i = mk3_control_index_of(MK3_K_PAD, (uint8_t)pad);
    msg m{};
    m.type = msg_type::noteon;
    m.channel = (uint8_t)mk3_cfg_channel(&blob_, i);
    m.a = (uint16_t)mk3_cfg_note_or_cc(&blob_, i);
    // mk3d sends min velocity 1 on a strike even for v5 == 0
    struct mk3_curve cv = { blob_.globals.curve_p1x, blob_.globals.curve_p1y,
                           blob_.globals.curve_p2x, blob_.globals.curve_p2y };
    uint8_t vel = mk3_apply_curve(v5, 31, &cv);
    m.b = vel == 0 ? 1 : vel;
    return m;
}

msg mapper::pad_release(int pad) const
{
    int i = mk3_control_index_of(MK3_K_PAD, (uint8_t)pad);
    msg m{};
    m.type = msg_type::noteoff;
    m.channel = (uint8_t)mk3_cfg_channel(&blob_, i);
    m.a = (uint16_t)mk3_cfg_note_or_cc(&blob_, i);
    m.b = 64;
    return m;
}

uint8_t mapper::pad_pressure(uint8_t nibble) const
{
    struct mk3_curve cv = { blob_.globals.curve_p1x, blob_.globals.curve_p1y,
                           blob_.globals.curve_p2x, blob_.globals.curve_p2y };
    return mk3_apply_curve(nibble, 15, &cv);
}

msg mapper::button(int bit, bool down) const
{
    msg m{};
    m.type = msg_type::cc;
    const control* c = control_for_bit(bit);
    if (!c)
        return m;
    m.channel = (uint8_t)mk3_cfg_channel(&blob_, c->core_index);
    m.a = (uint16_t)mk3_cfg_note_or_cc(&blob_, c->core_index);
    m.b = down ? 127 : 0;
    return m;
}

msg mapper::knob(int knob_index, uint16_t value) const
{
    int i = mk3_control_index_of(MK3_K_KNOB, (uint8_t)knob_index);
    msg m{};
    m.type = msg_type::cc;
    m.channel = (uint8_t)mk3_cfg_channel(&blob_, i);
    m.a = (uint16_t)mk3_cfg_note_or_cc(&blob_, i);
    m.b = (uint16_t)((value * 127) / KNOB_MAX);
    return m;
}

msg mapper::strip(uint16_t pos1024) const
{
    int i = mk3_control_index("TOUCH_STRIP");
    msg m{};
    m.type = msg_type::cc;
    m.channel = (uint8_t)mk3_cfg_channel(&blob_, i);
    m.a = (uint16_t)mk3_cfg_note_or_cc(&blob_, i);
    m.b = (uint16_t)((pos1024 * 127) / 1024);
    return m;
}

msg mapper::wheel(int delta_ticks) const
{
    int i = mk3_control_index("NAV_ENCODER");
    msg m{};
    m.type = msg_type::cc;
    m.channel = (uint8_t)mk3_cfg_channel(&blob_, i);
    m.a = (uint16_t)mk3_cfg_note_or_cc(&blob_, i);
    m.b = delta_ticks > 0 ? 1 : 127;
    return m;
}

} // namespace mk3
