/* palette.c - device palette data and matching. */
#include "palette.h"

static const struct mk3_rgb palette_table[] = {
    [MK3_COLOR_RED]        = {255, 32, 32},
    [MK3_COLOR_DIMRED]    = {128, 16, 16},
    [MK3_COLOR_ROSE]      = {255, 64, 96},
    [MK3_COLOR_ORANGE]    = {255, 128, 0},
    [MK3_COLOR_DIMORANGE] = {128, 64, 0},
    [MK3_COLOR_PEACH]     = {255, 176, 128},
    [MK3_COLOR_AMBER]     = {255, 176, 0},
    [MK3_COLOR_DIMAMBER]  = {128, 88, 0},
    [MK3_COLOR_YELLOW]    = {255, 224, 0},
    [MK3_COLOR_DIMYELLOW] = {128, 112, 0},
    [MK3_COLOR_LIME]      = {160, 255, 0},
    [MK3_COLOR_DIMLIME]    = {80, 128, 0},
    [MK3_COLOR_GREEN]     = {0, 255, 64},
    [MK3_COLOR_DIMGREEN]  = {0, 128, 32},
    [MK3_COLOR_SPRING]    = {0, 255, 128},
    [MK3_COLOR_DIMSPRING] = {0, 128, 64},
    [MK3_COLOR_TURQ]      = {0, 255, 224},
    [MK3_COLOR_DIMTURQ]   = {0, 128, 112},
    [MK3_COLOR_SKY]       = {64, 176, 255},
    [MK3_COLOR_DIMSKY]    = {32, 88, 128},
    [MK3_COLOR_BLUE]      = {32, 64, 255},
    [MK3_COLOR_DIMBLUE]   = {16, 32, 128},
    [MK3_COLOR_PURPLE]    = {128, 0, 255},
    [MK3_COLOR_DIMPURPLE] = {64, 0, 128},
    [MK3_COLOR_MAGENTA]   = {255, 0, 255},
    [MK3_COLOR_DIMMAGENTA]= {128, 0, 128},
    [MK3_COLOR_PINK]      = {255, 64, 176},
    [MK3_COLOR_DIMPINK]   = {128, 32, 88},
    [MK3_COLOR_WHITE]     = {255, 255, 255},
    [MK3_COLOR_GREY]      = {128, 128, 128},
    [MK3_COLOR_DARKGREY]  = {48, 48, 48},
};

#define PALETTE_TABLE_LEN (sizeof palette_table / sizeof palette_table[0])

struct mk3_rgb mk3_palette_rgb(uint8_t idx)
{
    if (idx < PALETTE_TABLE_LEN && palette_table[idx].r | palette_table[idx].g)
        return palette_table[idx];
    struct mk3_rgb black = {0, 0, 0};
    return black;
}

const struct mk3_dim_pair mk3_dim_pairs[MK3_DIM_PAIRS] = {
    {MK3_COLOR_RED, MK3_COLOR_DIMRED},
    {MK3_COLOR_ORANGE, MK3_COLOR_DIMORANGE},
    {MK3_COLOR_AMBER, MK3_COLOR_DIMAMBER},
    {MK3_COLOR_YELLOW, MK3_COLOR_DIMYELLOW},
    {MK3_COLOR_LIME, MK3_COLOR_DIMLIME},
    {MK3_COLOR_GREEN, MK3_COLOR_DIMGREEN},
    {MK3_COLOR_SPRING, MK3_COLOR_DIMSPRING},
    {MK3_COLOR_TURQ, MK3_COLOR_DIMTURQ},
    {MK3_COLOR_SKY, MK3_COLOR_DIMSKY},
    {MK3_COLOR_BLUE, MK3_COLOR_DIMBLUE},
    {MK3_COLOR_PURPLE, MK3_COLOR_DIMPURPLE},
    {MK3_COLOR_MAGENTA, MK3_COLOR_DIMMAGENTA},
    {MK3_COLOR_PINK, MK3_COLOR_DIMPINK},
};

uint8_t mk3_dim_variant(uint8_t c)
{
    for (int i = 0; i < MK3_DIM_PAIRS; i++)
        if (mk3_dim_pairs[i].bright == c)
            return mk3_dim_pairs[i].dim;
    return c;
}

uint8_t mk3_bright_variant(uint8_t c)
{
    for (int i = 0; i < MK3_DIM_PAIRS; i++)
        if (mk3_dim_pairs[i].dim == c)
            return mk3_dim_pairs[i].bright;
    return c;
}

const uint8_t mk3_palette_indices[MK3_PALETTE_IDX_COUNT] = {
    MK3_COLOR_DIMRED, MK3_COLOR_RED, MK3_COLOR_ROSE,
    MK3_COLOR_DIMORANGE, MK3_COLOR_ORANGE, MK3_COLOR_PEACH,
    MK3_COLOR_DIMAMBER, MK3_COLOR_AMBER,
    MK3_COLOR_DIMYELLOW, MK3_COLOR_YELLOW,
    MK3_COLOR_DIMSPRING, MK3_COLOR_SPRING,
    MK3_COLOR_DIMTURQ, MK3_COLOR_TURQ,
    MK3_COLOR_DIMGREEN, MK3_COLOR_GREEN,
    MK3_COLOR_DIMLIME, MK3_COLOR_LIME,
    MK3_COLOR_DIMSKY, MK3_COLOR_SKY,
    MK3_COLOR_DIMBLUE, MK3_COLOR_BLUE,
    MK3_COLOR_DIMPURPLE, MK3_COLOR_PURPLE,
    MK3_COLOR_DIMMAGENTA, MK3_COLOR_MAGENTA,
    MK3_COLOR_DIMPINK, MK3_COLOR_PINK,
    MK3_COLOR_DARKGREY, MK3_COLOR_GREY, MK3_COLOR_WHITE,
};

uint8_t mk3_nearest_palette_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    int best_dist = 0x7fffffff;
    uint8_t best = MK3_COLOR_WHITE;
    for (size_t i = 0; i < MK3_PALETTE_IDX_COUNT; i++) {
        struct mk3_rgb c = mk3_palette_rgb(mk3_palette_indices[i]);
        int dr = (int)c.r - r, dg = (int)c.g - g, db = (int)c.b - b;
        int d = dr * dr + dg * dg + db * db;
        if (d < best_dist) {
            best_dist = d;
            best = mk3_palette_indices[i];
        }
    }
    return best;
}
