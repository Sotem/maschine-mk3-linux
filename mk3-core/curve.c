/* curve.c - velocity/pressure response curve (cubic bezier, see curve.h).
 * No libm: the bezier is evaluated with plain double arithmetic and the
 * parameter for a given x is found by bisection, which is exact enough for
 * a 32-entry LUT (x(t) is monotonic for control points in [0,1]). */
#include "curve.h"

/* 1D cubic bezier with p0=0, p3=1: B(t) = 3u^2 t p1 + 3u t^2 p2 + t^3. */
static double bez(double t, double p1, double p2)
{
    double u = 1.0 - t;
    return 3.0 * u * u * t * p1 + 3.0 * u * t * t * p2 + t * t * t;
}

/* Solve bez(t, p1x, p2x) = x for t in [0,1] by bisection. */
static double bez_solve_x(double x, double p1x, double p2x)
{
    double lo = 0.0, hi = 1.0;
    for (int i = 0; i < 48; i++) {
        double mid = (lo + hi) / 2.0;
        if (bez(mid, p1x, p2x) < x)
            lo = mid;
        else
            hi = mid;
    }
    return (lo + hi) / 2.0;
}

uint8_t mk3_apply_curve(int in, int max, const struct mk3_curve *curve)
{
    double x, y;
    int r;
    if (in <= 0)
        return 0;
    if (in >= max)
        return 127;
    x = (double)in / (double)max;
    y = bez(bez_solve_x(x, curve->p1x, curve->p2x), curve->p1y, curve->p2y);
    r = (int)(y * 127.0 + 0.5);
    if (r < 0)
        r = 0;
    if (r > 127)
        r = 127;
    return (uint8_t)r;
}
