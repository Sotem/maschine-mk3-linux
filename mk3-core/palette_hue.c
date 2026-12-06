/* palette_hue.c - hue-to-palette matching (float; GUI-side only, not
 * compiled into the kernel module, which forbids SSE). */
#include "palette.h"

/* Hue wheel: bright palette entries with their hue angle in degrees. */
static const struct { uint8_t idx; float hue; } hue_wheel[] = {
    {MK3_COLOR_RED, 0.f},    {MK3_COLOR_ORANGE, 25.f},
    {MK3_COLOR_AMBER, 45.f}, {MK3_COLOR_YELLOW, 60.f},
    {MK3_COLOR_LIME, 90.f},  {MK3_COLOR_GREEN, 130.f},
    {MK3_COLOR_SPRING, 155.f}, {MK3_COLOR_TURQ, 180.f},
    {MK3_COLOR_SKY, 205.f},  {MK3_COLOR_BLUE, 240.f},
    {MK3_COLOR_PURPLE, 270.f}, {MK3_COLOR_MAGENTA, 300.f},
    {MK3_COLOR_PINK, 330.f}, {MK3_COLOR_ROSE, 345.f},
};
#define HUE_WHEEL_LEN (sizeof hue_wheel / sizeof hue_wheel[0])

uint8_t mk3_nearest_palette_hue(float hue_deg)
{
    float best_dist = 1e9f;
    uint8_t best = MK3_COLOR_WHITE;
    for (size_t i = 0; i < HUE_WHEEL_LEN; i++) {
        float d = hue_deg - hue_wheel[i].hue;
        if (d < 0) d = -d;
        if (d > 180.f) d = 360.f - d;
        if (d < best_dist) {
            best_dist = d;
            best = hue_wheel[i].idx;
        }
    }
    return best;
}
