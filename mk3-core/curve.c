/* curve.c - velocity/pressure response curve.
 * out = 127 * (in/max)^gamma. gamma=1 is linear and reproduces mk3d's exact
 * integer mapping; gamma<1 logarithmic (soft hits louder), gamma>1
 * exponential (only hard hits loud). No libm: ln via the atanh series,
 * exp via range-reduced Taylor + repeated squaring (y is always <= 0 here,
 * since 0 < in/max < 1 and gamma > 0). */
#include "curve.h"

static double mk3_ln(double b)
{
    double x = (b - 1.0) / (b + 1.0);
    double x2 = x * x;
    double term = x;
    double sum = 0.0;
    for (int n = 1; n < 512; n += 2) {
        sum += term / n;
        term *= x2;
    }
    return 2.0 * sum;
}

static double mk3_exp(double y)
{
    /* e^y = (e^(y/16))^16: y/16 is small, Taylor converges fast */
    double t = y / 16.0;
    double term = 1.0;
    double e = 1.0;
    for (int k = 1; k <= 18; k++) {
        term *= t / k;
        e += term;
    }
    e *= e; e *= e; e *= e; e *= e;   /* ^16 */
    return e;
}

uint8_t mk3_apply_curve(int in, int max, double gamma)
{
    double v;
    int r;
    if (in <= 0)
        return 0;
    if (in >= max)
        return 127;
    if (gamma == 1.0)
        return (uint8_t)((in * 127 + max / 2) / max);
    if (gamma < 0.0)
        gamma = -gamma;
    if (gamma < 0.01)
        gamma = 0.01;
    v = 127.0 * mk3_exp(gamma * mk3_ln((double)in / (double)max));
    r = (int)(v + 0.5);
    if (r < 1) r = 1;
    if (r > 127) r = 127;
    return (uint8_t)r;
}
