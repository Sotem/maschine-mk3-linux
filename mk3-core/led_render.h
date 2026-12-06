/* led_render.h - resolves the configuration into HID LED reports 0x80/0x81. */
#ifndef MK3_LED_RENDER_H
#define MK3_LED_RENDER_H

#include "mk3_cfg.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Full LED state: report 0x80 (62 bytes) + report 0x81 (41 bytes). */
struct mk3_led_state {
    uint8_t r80[62];
    uint8_t r81[41];
};

/* Buttons whose LED is fixed (not user-configurable): forced to their code
 * default color - white, except PLAY (green) and RECORD (red). Returns the
 * fixed palette index, or -1 if the control's LED stays configurable. */
int32_t mk3_fixed_led_color(const struct mk3_control *c);

/* Resolve the full LED state. pressed is a bitmap over control indices
 * (MK3_CONTROL_COUNT bits); dim_color_leds selects the hardware dimming
 * (group buttons and pads show dim variants); strip_touch is the finger
 * position 0-1024 while the strip is touched, -1 otherwise: then the 3
 * strip LEDs closest to the finger light at maximum brightness and the
 * rest stay off. */
void mk3_resolve_leds(const struct mk3_cfg_blob *cfg,
                      const uint8_t *pressed,
                      int dim_color_leds,
                      int strip_touch,
                      struct mk3_led_state *out);

#ifdef __cplusplus
}
#endif

#endif /* MK3_LED_RENDER_H */
