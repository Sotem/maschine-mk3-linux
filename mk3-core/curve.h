/* curve.h - velocity/pressure response curve: a cubic bezier with fixed
 * endpoints (0,0)-(1,1) and two draggable control points, all normalized
 * to 0..1. Linear is p1=(1/3,1/3), p2=(2/3,2/3); pulling the curve above
 * the diagonal makes soft hits louder (log-like), below it only hard hits
 * get loud (exp-like). */
#ifndef MK3_CURVE_H
#define MK3_CURVE_H

#include "mk3_core.h"

#ifdef __cplusplus
extern "C" {
#endif

struct mk3_curve {
    double p1x, p1y;   /* first control point, 0..1 */
    double p2x, p2y;   /* second control point, 0..1 */
};

/* Exactly linear response (bezier through the diagonal). */
#define MK3_CURVE_LINEAR { 1.0/3.0, 1.0/3.0, 2.0/3.0, 2.0/3.0 }

/* Map v (0..max) to 0..127 through the bezier curve. */
uint8_t mk3_apply_curve(int v, int max, const struct mk3_curve *curve);

#ifdef __cplusplus
}
#endif

#endif /* MK3_CURVE_H */
