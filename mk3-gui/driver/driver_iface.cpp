// driver_iface.cpp - talks to the mk3 kernel driver through its misc-device
// sysfs attributes (config/led_state/idle_ms/override/frame).
#include "driver_iface.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>

namespace mk3 {

static bool file_readable(const std::string& p)
{
    std::ifstream f(p);
    return f.good();
}

driver_iface::driver_iface(std::string base) : base_(std::move(base)) {}

bool driver_iface::available() const
{
    return file_readable(base_ + "/led_state");
}

bool driver_iface::push_config(const config& cfg)
{
    struct mk3_cfg_blob blob = cfg.to_blob();
    std::ofstream f(base_ + "/config", std::ios::binary | std::ios::trunc);
    if (!f)
        return false;
    f.write(reinterpret_cast<const char*>(&blob), sizeof blob);
    return f.good();
}

bool driver_iface::read_led_state(led_state& leds)
{
    uint8_t buf[62 + 41];
    std::ifstream f(base_ + "/led_state", std::ios::binary);
    if (!f)
        return false;
    f.read(reinterpret_cast<char*>(buf), sizeof buf);
    if (f.gcount() != (std::streamsize)sizeof buf)
        return false;
    std::copy(buf, buf + 62, leds.r80.begin());
    std::copy(buf + 62, buf + sizeof buf, leds.r81.begin());
    return true;
}

long driver_iface::idle_ms()
{
    std::ifstream f(base_ + "/idle_ms");
    long v = -1;
    if (f)
        f >> v;
    return v;
}

bool driver_iface::set_override(bool on)
{
    std::ofstream f(base_ + "/override");
    if (!f)
        return false;
    f << (on ? 1 : 0) << std::endl;
    return f.good();
}

bool driver_iface::write_frame(const led_state& frame)
{
    uint8_t buf[62 + 41];
    std::copy(frame.r80.begin(), frame.r80.end(), buf);
    std::copy(frame.r81.begin(), frame.r81.end(), buf + 62);
    std::ofstream f(base_ + "/frame", std::ios::binary | std::ios::trunc);
    if (!f)
        return false;
    f.write(reinterpret_cast<const char*>(buf), sizeof buf);
    return f.good();
}

} // namespace mk3
