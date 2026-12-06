/* golden_check.c - replays the golden LED dump configs through mk3_core and
 * prints the same format; diff against the old mk3-gui implementation's
 * output. Used by the mk3-gui test suite (via a shell test) and by the
 * mk3-driver build verification. */
#include <stdio.h>
#include <string.h>
#include "mk3-core/mk3_cfg.h"
#include "mk3-core/led_render.h"

static struct mk3_cfg_blob cfg;

static void setc(const char *name, int color, int press)
{
    int i = mk3_control_index(name);
    if (i < 0) { fprintf(stderr, "missing control %s\n", name); return; }
    if (color >= 0) cfg.controls[i].led_color = color;
    if (press >= 0) cfg.controls[i].led_press_color = press;
}

static void press(uint8_t *bmp, const char *name)
{
    int i = mk3_control_index(name);
    if (i >= 0)
        bmp[i / 8] |= (uint8_t)(1u << (i % 8));
}

/* expected output, captured from the pre-port mk3-gui C++ implementation
 * (resolve_leds over the same representative configs) */
static const char *golden[] = {
    "default-idle r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 45 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45",
    "default-display r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 42 42 42 42 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42",
    "group-red-pressed r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45",
    "group-red-display r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 42 42 42 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42",
    "group-green-pressed r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 29 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45",
    "pad1-green-pressed r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 45 45 45 45 45 45 45 45 45 45 45 45 30 45 45 45",
    "pad1-green-idle r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 45 45 45 45 45 45 45 45 45 45 45 45 29 45 45 45",
    "pad1-green-display r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 6 42 42 42 42 42 42 42 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 42 30 42 42 42",
    "gradient50 r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 42 42 42 42 42 42 42 42 42 42 0 0 0 0 0 0 0 0 0 0 0 0 0 45 45 45 45 45 45 45 45 45 45 45 45 29 45 45 45",
    "gradient-dimblue-red r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 45 45 45 45 53 53 53 61 61 61 61 61 0 0 0 0 0 0 0 0 0 0 0 0 0 45 45 45 45 45 45 45 45 45 45 45 45 29 45 45 45",
    "touch-center r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 0 0 0 0 0 0 0 0 0 0 0 62 62 62 0 0 0 0 0 0 0 0 0 0 0 45 45 45 45 45 45 45 45 45 45 45 45 29 45 45 45",
    "touch-left-edge r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 42 42 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 45 45 45 45 45 45 45 45 45 45 45 45 29 45 45 45",
    "touch-right-edge r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 6 6 45 45 45 45 45 45 45 45 45 45 45 45 29 45 45 45",
    "touch-display r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 6 42 42 42 42 42 42 42 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 0 0 0 0 0 0 0 0 0 0 0 62 62 62 0 0 0 0 0 0 0 0 0 0 0 42 42 42 42 42 42 42 42 42 42 42 42 30 42 42 42",
    "base-lime r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 33 33 33 33 33 33 33 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 34 34 34 34 r81: 45 45 45 45 53 53 53 61 61 61 61 61 61 61 61 61 61 61 6 6 6 6 6 6 6 33 33 33 33 33 33 33 33 33 33 33 33 29 33 33 33",
    "base-lime-display r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 6 34 34 34 34 34 34 34 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 34 34 34 34 r81: 45 45 45 45 53 53 53 61 61 61 61 61 61 61 61 61 61 61 6 6 6 6 6 6 6 34 34 34 34 34 34 34 34 34 34 34 34 30 34 34 34",
    "nav-colors r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 5 33 33 33 33 33 33 33 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 10 34 34 62 r81: 45 45 45 45 53 53 53 61 61 61 61 61 61 61 61 61 61 61 6 6 6 6 6 6 6 33 33 33 33 33 33 33 33 33 33 33 33 29 33 33 33",
    "strip-dimblue r80: 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 45 45 45 45 45 45 45 45 78 78 78 78 30 6 78 78 78 78 78 78 78 78 78 78 78 78 78 78 78 42 42 42 42 r81: 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45 45",
};

static char outbuf[8192];
static size_t outlen;

static void dump(const char *tag, const uint8_t *pressed, int dim, int touch)
{
    struct mk3_led_state s;
    size_t n;
    mk3_resolve_leds(&cfg, pressed, dim, touch, &s);
    n = (size_t)snprintf(outbuf + outlen, sizeof outbuf - outlen,
                         "%s r80:", tag);
    outlen += n;
    for (size_t i = 0; i < sizeof s.r80; i++) {
        n = (size_t)snprintf(outbuf + outlen, sizeof outbuf - outlen, " %d", s.r80[i]);
        outlen += n;
    }
    n = (size_t)snprintf(outbuf + outlen, sizeof outbuf - outlen, " r81:");
    outlen += n;
    for (size_t i = 0; i < sizeof s.r81; i++) {
        n = (size_t)snprintf(outbuf + outlen, sizeof outbuf - outlen, " %d", s.r81[i]);
        outlen += n;
    }
    outbuf[outlen++] = '\n';
}

int main(void)
{
    uint8_t pressed[16];

    mk3_cfg_defaults(&cfg);
    memset(pressed, 0, sizeof pressed);
    dump("default-idle", pressed, 1, -1);
    dump("default-display", pressed, 0, -1);
    setc("GROUP_A", MK3_COLOR_RED, MK3_COLOR_WHITE);
    press(pressed, "GROUP_A");
    dump("group-red-pressed", pressed, 1, -1);
    dump("group-red-display", pressed, 0, -1);
    setc("GROUP_A", -1, MK3_COLOR_GREEN);
    memset(pressed, 0, sizeof pressed);
    press(pressed, "GROUP_A");
    dump("group-green-pressed", pressed, 1, -1);
    memset(pressed, 0, sizeof pressed);
    setc("PAD_1", MK3_COLOR_GREEN, -1);
    press(pressed, "PAD_1");
    dump("pad1-green-pressed", pressed, 1, -1);
    memset(pressed, 0, sizeof pressed);
    dump("pad1-green-idle", pressed, 1, -1);
    dump("pad1-green-display", pressed, 0, -1);
    cfg.globals.strip_gradient = 50;
    dump("gradient50", pressed, 1, -1);
    cfg.globals.strip_led_left = MK3_COLOR_DIMBLUE;
    cfg.globals.strip_led_right = MK3_COLOR_RED;
    dump("gradient-dimblue-red", pressed, 1, -1);
    dump("touch-center", pressed, 1, 512);
    dump("touch-left-edge", pressed, 1, 20);
    dump("touch-right-edge", pressed, 1, 1024);
    dump("touch-display", pressed, 0, 512);
    cfg.globals.base_led_color = MK3_COLOR_LIME;
    cfg.globals.strip_gradient = 100;
    dump("base-lime", pressed, 1, -1);
    dump("base-lime-display", pressed, 0, -1);
    {
        int i = mk3_control_index("NAV_ENCODER");
        cfg.controls[i].led_dir[0] = MK3_COLOR_ORANGE;
        cfg.controls[i].led_dir[3] = MK3_COLOR_PINK;
    }
    dump("nav-colors", pressed, 1, -1);
    mk3_cfg_defaults(&cfg);
    cfg.globals.strip_led_left = MK3_COLOR_DIMBLUE;
    cfg.globals.strip_led_right = MK3_COLOR_DIMBLUE;
    dump("strip-dimblue", pressed, 1, -1);

    /* compare with the captured golden output */
    {
        static char expect[8192];
        size_t elen = 0;
        int k = 0;
        for (size_t i = 0; i < sizeof golden / sizeof golden[0]; i++) {
            size_t l = strlen(golden[i]);
            memcpy(expect + elen, golden[i], l);
            elen += l;
            expect[elen++] = '\n';
        }
        if (outlen != elen || memcmp(outbuf, expect, elen) != 0) {
            for (k = 0; k < (int)elen && k < (int)outlen && outbuf[k] == expect[k]; k++)
                ;
            fprintf(stderr, "golden mismatch at offset %d\n", k);
            fputs("expected:\n", stderr);
            fwrite(expect, 1, elen, stderr);
            fputs("got:\n", stderr);
            fwrite(outbuf, 1, outlen, stderr);
            return 1;
        }
        printf("golden LED equivalence: %d vectors OK\n",
               (int)(sizeof golden / sizeof golden[0]));
    }
    return 0;
}
