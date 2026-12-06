/* led_render.c - resolves the configuration + pressed state into the full
 * HID LED reports. Port of mk3-gui's resolve_leds; shared with the kernel
 * driver so hardware and on-screen rendering never drift. */
#include "led_render.h"
#include "palette.h"

static void led_set(struct mk3_led_state *s, int index, uint8_t v)
{
    if (index >= 0 && index < (int)sizeof s->r80)
        s->r80[index] = v;
}

static void pad_led_set(struct mk3_led_state *s, int pad, uint8_t v)
{
    for (int slot = 0; slot < MK3_PAD_COUNT; slot++)
        if (mk3_pad_led_slot_order[slot] == pad && MK3_PAD_LED_BASE + slot < (int)sizeof s->r81)
            s->r81[MK3_PAD_LED_BASE + slot] = v;
}

static void strip_led_set(struct mk3_led_state *s, int index, uint8_t v)
{
    if (index >= 0 && index < MK3_STRIP_LED_COUNT)
        s->r81[index] = v;
}

static int pressed_has(const uint8_t *pressed, int i)
{
    return pressed && (pressed[i / 8] >> (i % 8)) & 1;
}

/* floor(a/b) for b > 0 (kernel-safe: no FPU anywhere in this file) */
static int floor_div(int a, int b)
{
    int q = a / b;
    if ((a % b) < 0)
        q--;
    return q;
}

int32_t mk3_fixed_led_color(const struct mk3_control *c)
{
    if (!c)
        return -1;
    if (mk3_streq(c->name, "PLAY"))
        return MK3_COLOR_GREEN;
    if (mk3_streq(c->name, "RECORD"))
        return MK3_COLOR_RED;
    static const char *fixed_white[] = {
        "CHANNEL", "PLUG-IN", "ARRANGER", "MIXER", "BROWSER", "SAMPLING",
        "LEFT_ARROW", "RIGHT_ARROW", "FILE", "SETTINGS", "AUTO", "MACRO",
        "PITCH", "MOD", "PERFORM", "NOTES",
        "DISPLAY_L1", "DISPLAY_L2", "DISPLAY_L3", "DISPLAY_L4",
        "DISPLAY_R1", "DISPLAY_R2", "DISPLAY_R3", "DISPLAY_R4",
        "FIXED_VEL", "PAD_MODE", "KEYBOARD", "CHORDS", "STEP",
        "SCENE", "PATTERN", "EVENTS", "VARIATION", "DUPLICATE", "SELECT",
        "SOLO", "MUTE", "RESTART", "ERASE", "TAP", "FOLLOW", "STOP", "SHIFT",
        "VOLUME", "NOTE_REPEAT", "SWING", "LOCK", "TEMPO",
    };
    for (size_t i = 0; i < sizeof fixed_white / sizeof fixed_white[0]; i++)
        if (mk3_streq(c->name, fixed_white[i]))
            return MK3_COLOR_WHITE;
    return -1;
}

void mk3_resolve_leds(const struct mk3_cfg_blob *cfg,
                      const uint8_t *pressed,
                      int dim_color_leds,
                      int strip_touch,
                      struct mk3_led_state *out)
{
    struct mk3_rgb left, right;
    int finger = -1;
    int n;

    for (size_t i = 0; i < sizeof out->r80; i++)
        out->r80[i] = 0;
    for (size_t i = 0; i < sizeof out->r81; i++)
        out->r81[i] = 0;

    /* button LEDs (NAV_ENCODER ring handled below) */
    for (int i = 0; i < MK3_CONTROL_COUNT; i++) {
        const struct mk3_control *c = &mk3_controls[i];
        if (c->led_slot < 0 || c->kind == MK3_K_ENCODER)
            continue;
        int32_t color = mk3_cfg_led_color(cfg, i);
        if (pressed_has(pressed, i))
            color = mk3_cfg_led_press_color(cfg, i);
        /* group buttons A-H stay dim even while pressed */
        if (dim_color_leds &&
            c->led_slot >= MK3_LED_COLOR_A && c->led_slot < MK3_LED_COLOR_A + 8)
            color = mk3_dim_variant((uint8_t)color);
        led_set(out, c->led_slot, (uint8_t)color);
    }
    /* NAV_ENCODER ring: slots 58-61 = up/left/right/down */
    for (int dir = 0; dir < 4; dir++)
        led_set(out, MK3_LED_ENC_TOP + dir, (uint8_t)mk3_cfg_nav_led(cfg, dir));
    /* pads: dim variant normally, non-dim variant while held (hardware) */
    for (int i = 0; i < MK3_CONTROL_COUNT; i++) {
        const struct mk3_control *c = &mk3_controls[i];
        if (c->kind != MK3_K_PAD)
            continue;
        int32_t color = mk3_cfg_led_color(cfg, i);
        if (pressed_has(pressed, i)) {
            color = mk3_cfg_led_press_color(cfg, i);
            if (dim_color_leds)
                color = mk3_bright_variant((uint8_t)color);
        } else if (dim_color_leds) {
            color = mk3_dim_variant((uint8_t)color);
        }
        pad_led_set(out, c->aux, (uint8_t)color);
    }
    /* touch strip: gradient over the first N LEDs, or while touched only the
     * 3 LEDs closest to the finger at maximum brightness (non-dim variant) */
    n = cfg->globals.strip_gradient * MK3_STRIP_LED_COUNT / 100;
    left = mk3_palette_rgb((uint8_t)mk3_cfg_strip_led(cfg, 1));
    right = mk3_palette_rgb((uint8_t)mk3_cfg_strip_led(cfg, 0));
    if (strip_touch >= 0) {
        if (strip_touch > 1024)
            strip_touch = 1024;
        finger = strip_touch * MK3_STRIP_LED_COUNT / 1025;   /* 0..24 */
    }
    for (int i = 0; i < MK3_STRIP_LED_COUNT; i++) {
        int den = MK3_STRIP_LED_COUNT - 1;
        uint8_t r = (uint8_t)(left.r + floor_div((right.r - left.r) * i, den));
        uint8_t g = (uint8_t)(left.g + floor_div((right.g - left.g) * i, den));
        uint8_t b = (uint8_t)(left.b + floor_div((right.b - left.b) * i, den));
        uint8_t color = mk3_nearest_palette_rgb(r, g, b);
        if (finger >= 0) {
            int d = i - finger;
            if (d < 0) d = -d;
            strip_led_set(out, i,
                          d <= 1 ? mk3_bright_variant(color) : MK3_COLOR_OFF);
        } else {
            strip_led_set(out, i, i < n ? color : MK3_COLOR_OFF);
        }
    }
}
