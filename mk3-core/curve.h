/* curve.h - velocity/pressure response curve. */
#ifndef MK3_CURVE_H
#define MK3_CURVE_H

#include "mk3_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Map v (0..max) to 0..127 through a gamma curve:
 * gamma < 1 logarithmic (soft hits loud), 1 linear, > 1 exponential. */
uint8_t mk3_apply_curve(int v, int max, double gamma);

#ifdef __cplusplus
}
#endif

#endif /* MK3_CURVE_H */
