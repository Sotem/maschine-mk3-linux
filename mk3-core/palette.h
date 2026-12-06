/* palette.h - device color palette as RGB approximations and hue matching. */
#ifndef MK3_PALETTE_H
#define MK3_PALETTE_H

#include "mk3_core.h"

#ifdef __cplusplus
extern "C" {
#endif

struct mk3_rgb { uint8_t r, g, b; };

/* Approximate RGB for each palette index. */
struct mk3_rgb mk3_palette_rgb(uint8_t idx);

/* Bright/dim palette pairs; colors without a dim variant (white, grey,
 * rose, peach) map to themselves. */
#define MK3_DIM_PAIRS 13
struct mk3_dim_pair { uint8_t bright, dim; };
extern const struct mk3_dim_pair mk3_dim_pairs[MK3_DIM_PAIRS];

/* Dim variant of a palette color (idempotent). */
uint8_t mk3_dim_variant(uint8_t c);
/* Non-dim variant of a palette color (idempotent). */
uint8_t mk3_bright_variant(uint8_t c);

/* Nearest palette index for a hue in degrees (rainbow approximation). */
uint8_t mk3_nearest_palette_hue(float hue_deg);

/* All palette indices except OFF, for RGB matching. */
#define MK3_PALETTE_IDX_COUNT 31
extern const uint8_t mk3_palette_indices[MK3_PALETTE_IDX_COUNT];

/* Nearest palette index for an RGB color (strip gradient blends). */
uint8_t mk3_nearest_palette_rgb(uint8_t r, uint8_t g, uint8_t b);

#ifdef __cplusplus
}
#endif

#endif /* MK3_PALETTE_H */
