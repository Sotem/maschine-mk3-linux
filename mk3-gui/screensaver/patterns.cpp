// patterns.cpp - ripple / wave / star sparkle / snake rainbow patterns.
#include "patterns.hpp"
#include "../device/mk3.hpp"
#include "../model/layout.hpp"
#include "../model/led_state.hpp"

#include <cmath>

namespace mk3 {

bool parse_pattern(const std::string& name, pattern& out)
{
    if (name == "ripple")  { out = pattern::ripple;  return true; }
    if (name == "wave")    { out = pattern::wave;    return true; }
    if (name == "sparkle") { out = pattern::sparkle; return true; }
    if (name == "snake")   { out = pattern::snake;   return true; }
    return false;
}

const char* pattern_name(pattern p)
{
    switch (p) {
    case pattern::ripple:  return "ripple";
    case pattern::wave:    return "wave";
    case pattern::sparkle: return "sparkle";
    case pattern::snake:   return "snake";
    }
    return "?";
}

// deterministic pseudo-random from an integer (for sparkle)
static float frand(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return (float)(x & 0xFFFFFF) / (float)0x1000000;
}

static float hue_at(float deg)
{
    float h = std::fmod(deg, 360.f);
    if (h < 0) h += 360.f;
    return h;
}

// Fill all button LED slots (non-pad controls with a slot).
template <typename F>
static void fill_buttons(led_state& out, F&& hue_fn, double t)
{
    for (const auto& c : control_table) {
        if (c.led_slot < 0 || c.k == kind::pad)
            continue;
        led_set(out, c.led_slot,
                            nearest_palette_hue(hue_fn(c, t)));
    }
}

// Fill all pad LEDs.
template <typename F>
static void fill_pads(led_state& out, F&& hue_fn, double t)
{
    for (const auto& c : control_table) {
        if (c.k != kind::pad)
            continue;
        pad_led_set(out, c.aux, nearest_palette_hue(hue_fn(c, t)));
    }
}

static void fill_strip_hue(led_state& out, double t, float speed)
{
    for (int i = 0; i < STRIP_LED_COUNT; i++)
        strip_led_set(out, i,
            nearest_palette_hue(hue_at(i * 14.f + (float)(t * speed))));
}

// Fill the 4 NAV_ENCODER ring LEDs (slots 58-61 = up/left/right/down).
template <typename F>
static void fill_nav(led_state& out, F&& hue_fn, double t)
{
    for (int dir = 0; dir < 4; dir++)
        led_set(out, LED_ENC_TOP + dir,
                            nearest_palette_hue(hue_fn(dir, t)));
}

void render_pattern(pattern p, double t, led_state& out)
{
    out = led_state{};
    switch (p) {
    case pattern::ripple: {
        // expanding rainbow ring from the pad-grid center
        constexpr float cx = 0.72f, cy = 0.72f;
        fill_buttons(out, [&](const control& c, double) {
            float mx = c.r.x + c.r.w / 2, my = c.r.y + c.r.h / 2;
            float d = std::sqrt((mx - cx) * (mx - cx) + (my - cy) * (my - cy));
            return hue_at(d * 500.f - (float)t * 120.f);
        }, t);
        fill_pads(out, [&](const control& c, double) {
            float mx = c.r.x + c.r.w / 2, my = c.r.y + c.r.h / 2;
            float d = std::sqrt((mx - cx) * (mx - cx) + (my - cy) * (my - cy));
            return hue_at(d * 500.f - (float)t * 120.f);
        }, t);
        fill_strip_hue(out, t, 60.f);
        fill_nav(out, [&](int dir, double) {
            return hue_at(dir * 90.f - (float)t * 120.f);
        }, t);
        break;
    }
    case pattern::wave: {
        // diagonal hue wave sweeping left to right
        fill_buttons(out, [&](const control& c, double) {
            return hue_at((c.r.x + c.r.w / 2) * 500.f + (float)t * 90.f);
        }, t);
        fill_pads(out, [&](const control& c, double) {
            return hue_at((c.aux % 4) * 40.f + (c.aux / 4) * 30.f + (float)t * 60.f);
        }, t);
        fill_strip_hue(out, t, 90.f);
        fill_nav(out, [&](int dir, double) {
            return hue_at(dir * 90.f + (float)t * 90.f);
        }, t);
        break;
    }
    case pattern::sparkle: {
        // each LED lights randomly in time buckets (~6/s) with a random hue
        uint32_t bucket = (uint32_t)(t * 6.0);
        for (const auto& c : control_table) {
            if (c.led_slot < 0 || c.k == kind::pad)
                continue;
            uint32_t slot = (uint32_t)c.led_slot;
            if (frand(slot * 7919u + bucket * 104729u) < 0.35f)
                led_set(out, c.led_slot,
                    nearest_palette_hue(frand(slot * 31u + bucket) * 360.f));
        }
        for (const auto& c : control_table) {
            if (c.k != kind::pad)
                continue;
            if (frand((uint32_t)c.aux * 7919u + bucket * 104729u) < 0.4f)
                pad_led_set(out, c.aux,
                    nearest_palette_hue(frand((uint32_t)c.aux * 31u + bucket) * 360.f));
        }
        for (int i = 0; i < STRIP_LED_COUNT; i++)
            if (frand((uint32_t)i * 7919u + bucket * 104729u) < 0.4f)
                strip_led_set(out, i,
                    nearest_palette_hue(frand((uint32_t)i * 31u + bucket) * 360.f));
        for (int dir = 0; dir < 4; dir++) {
            if (frand((uint32_t)dir * 7919u + bucket * 104729u) < 0.35f)
                led_set(out, LED_ENC_TOP + dir,
                    nearest_palette_hue(frand((uint32_t)dir * 31u + bucket) * 360.f));
        }
        break;
    }
    case pattern::snake: {
        // bright segment travels the strip, then snakes across the pads
        float pos = std::fmod((float)t * 8.f, (float)(STRIP_LED_COUNT + PAD_COUNT));
        for (int i = 0; i < STRIP_LED_COUNT; i++) {
            float d = std::fabs(i - pos);
            strip_led_set(out, i,
                d < 3.f ? nearest_palette_hue(hue_at((float)t * 120.f))
                        : (uint8_t)COLOR_OFF);
        }
        float ppos = pos - STRIP_LED_COUNT;
        fill_pads(out, [&](const control& c, double) {
            if (ppos < 0)
                return hue_at(c.aux * 20.f);
            float d = std::fabs(c.aux - ppos);
            return d < 3.f ? hue_at((float)t * 120.f + c.aux * 20.f)
                           : hue_at((c.aux % 4) * 40.f + (float)t * 20.f);
        }, t);
        fill_buttons(out, [&](const control& c, double) {
            return hue_at((c.r.x + c.r.y) * 300.f - (float)t * 40.f);
        }, t);
        // one nav direction lit at a time, chasing around the ring
        float npos = std::fmod((float)t * 2.f, 4.f);
        fill_nav(out, [&](int dir, double) {
            float d = std::fabs(dir - npos);
            return d < 0.5f ? hue_at((float)t * 120.f + dir * 90.f)
                            : hue_at(dir * 90.f);
        }, t);
        break;
    }
    }
}

} // namespace mk3
