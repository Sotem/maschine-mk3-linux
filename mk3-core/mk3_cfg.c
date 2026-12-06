/* mk3_cfg.c - configuration defaults and effective-value resolution. */
#include "mk3_cfg.h"
#include "curve.h"
#include "default_map.h"
#include "led_render.h"

int mk3_cfg_blob_valid(const struct mk3_cfg_blob *blob, size_t len)
{
    if (!blob || len != sizeof(struct mk3_cfg_blob))
        return 0;
    if (blob->magic != MK3_CFG_MAGIC || blob->version != MK3_CFG_VERSION)
        return 0;
    if (blob->globals_len != sizeof(struct mk3_cfg_globals))
        return 0;
    return 1;
}

void mk3_cfg_defaults(struct mk3_cfg_blob *cfg)
{
    if (!cfg)
        return;
    for (int i = 0; i < MK3_CONTROL_COUNT; i++) {
        struct mk3_ctrl_cfg *cc = &cfg->controls[i];
        cc->note_or_cc = mk3_default_note_or_cc(&mk3_controls[i]);
        cc->channel = -1;
        cc->led_color = -1;
        cc->led_press_color = -1;
        cc->led_dir[0] = cc->led_dir[1] = cc->led_dir[2] = cc->led_dir[3] = -1;
        cc->flags = MK3_ROUTE_MIDI;
    }
    cfg->globals.global_channel = 0;
    {
        struct mk3_curve lin = MK3_CURVE_LINEAR;
        cfg->globals.curve_p1x = lin.p1x;
        cfg->globals.curve_p1y = lin.p1y;
        cfg->globals.curve_p2x = lin.p2x;
        cfg->globals.curve_p2y = lin.p2y;
    }
    cfg->globals.base_led_color = MK3_COLOR_BLUE;
    cfg->globals.strip_gradient = 100;
    cfg->globals.strip_led_left = -1;
    cfg->globals.strip_led_right = -1;
    cfg->globals.idle_minutes = 5;
    cfg->globals.screensaver_fps = 25;
    cfg->globals.patterns_mask = 0x0F;   /* all four patterns */
}

int32_t mk3_cfg_channel(const struct mk3_cfg_blob *cfg, int i)
{
    if (i < 0 || i >= MK3_CONTROL_COUNT)
        return cfg->globals.global_channel;
    if (cfg->controls[i].channel >= 0)
        return cfg->controls[i].channel;
    return cfg->globals.global_channel;
}

int32_t mk3_cfg_led_color(const struct mk3_cfg_blob *cfg, int i)
{
    if (i >= 0 && i < MK3_CONTROL_COUNT) {
        int32_t fixed = mk3_fixed_led_color(&mk3_controls[i]);
        if (fixed >= 0)
            return fixed;
        if (cfg->controls[i].led_color >= 0)
            return cfg->controls[i].led_color;
    }
    return cfg->globals.base_led_color;
}

int32_t mk3_cfg_led_press_color(const struct mk3_cfg_blob *cfg, int i)
{
    if (i >= 0 && i < MK3_CONTROL_COUNT) {
        int32_t fixed = mk3_fixed_led_color(&mk3_controls[i]);
        if (fixed >= 0)
            return fixed;
        if (cfg->controls[i].led_press_color >= 0)
            return cfg->controls[i].led_press_color;
    }
    return mk3_cfg_led_color(cfg, i);
}

int32_t mk3_cfg_nav_led(const struct mk3_cfg_blob *cfg, int dir)
{
    int i = mk3_control_index("NAV_ENCODER");
    if (i >= 0 && dir >= 0 && dir < 4 && cfg->controls[i].led_dir[dir] >= 0)
        return cfg->controls[i].led_dir[dir];
    return cfg->globals.base_led_color;
}

int32_t mk3_cfg_strip_led(const struct mk3_cfg_blob *cfg, int left)
{
    int32_t v = left ? cfg->globals.strip_led_left : cfg->globals.strip_led_right;
    return v >= 0 ? v : (int32_t)cfg->globals.base_led_color;
}

int32_t mk3_cfg_note_or_cc(const struct mk3_cfg_blob *cfg, int i)
{
    if (i < 0 || i >= MK3_CONTROL_COUNT)
        return -1;
    if (cfg->controls[i].note_or_cc >= 0)
        return cfg->controls[i].note_or_cc;
    return mk3_default_note_or_cc(&mk3_controls[i]);
}
