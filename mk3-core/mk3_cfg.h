/* mk3_cfg.h - configuration shared between mk3-gui and the mk3 kernel
 * driver. The GUI persists config.json and pushes this blob to the driver;
 * the blob is derived from the same field list so future config fields
 * flow into it without driver changes (version-gated). */
#ifndef MK3_CFG_H
#define MK3_CFG_H

#include "mk3_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* routing flags (per control) */
#define MK3_ROUTE_MIDI_BIT 0
#define MK3_ROUTE_MIDI     (1u << MK3_ROUTE_MIDI_BIT)

/* Global configuration fields. Single source of truth: adding a field here
 * extends both the GUI serialization (via its config field list) and the
 * driver blob; the driver bumps MK3_CFG_VERSION when the layout changes. */
#define MK3_CFG_GLOBAL_FIELDS(X) \
    X(int32_t, global_channel)    /* 0-15 (MIDI channels 1-16) */ \
    X(double, curve_p1x)         /* velocity bezier control point 1, 0..1 */ \
    X(double, curve_p1y) \
    X(double, curve_p2x)         /* velocity bezier control point 2, 0..1 */ \
    X(double, curve_p2y) \
    X(int32_t, base_led_color)    /* palette index */ \
    X(int32_t, strip_gradient)   /* 0-100% of the strip lit from the left */ \
    X(int32_t, strip_led_left)    /* -1 = base color */ \
    X(int32_t, strip_led_right)   /* -1 = base color */ \
    X(int32_t, idle_minutes)      /* accepted for completeness (GUI feature) */ \
    X(int32_t, screensaver_fps)   /* accepted for completeness (GUI feature) */ \
    X(uint32_t, patterns_mask)    /* bit per pattern (GUI feature) */

#define MK3_DECLARE_GLOBAL(type, name) type name;
struct mk3_cfg_globals {
    MK3_CFG_GLOBAL_FIELDS(MK3_DECLARE_GLOBAL)
};

/* Per-control overrides; -1 means "inherit the global/base value". */
struct mk3_ctrl_cfg {
    int32_t note_or_cc;        /* pads: MIDI note; others: CC number */
    int32_t channel;           /* -1 = global channel */
    int32_t led_color;         /* palette index, -1 = base color */
    int32_t led_press_color;   /* palette index while held, -1 = led_color */
    int32_t led_dir[4];        /* NAV_ENCODER ring, -1 = base color */
    uint32_t flags;            /* MK3_ROUTE_* */
};

#define MK3_CFG_MAGIC   0x4D4B3343u  /* "MK3C" */
#define MK3_CFG_VERSION 2u

/* Wire format of the sysfs config push; packed so the size check in the
 * driver rejects truncated or padded writes. */
#pragma pack(push, 1)
struct mk3_cfg_blob {
    uint32_t magic;
    uint32_t version;
    uint32_t globals_len;      /* sizeof(struct mk3_cfg_globals) at build */
    struct mk3_cfg_globals globals;
    struct mk3_ctrl_cfg controls[MK3_CONTROL_COUNT];
};
#pragma pack(pop)

/* Default values for a fresh configuration (mk3d mapping, blue base). */
void mk3_cfg_defaults(struct mk3_cfg_blob *cfg);

/* Structural validation of a config push: exact packed size, magic,
 * version and globals length must match this build. Returns 1 when the
 * blob can be swapped in, 0 otherwise. */
int mk3_cfg_blob_valid(const struct mk3_cfg_blob *blob, size_t len);

/* Effective values after inheritance. */
int32_t mk3_cfg_channel(const struct mk3_cfg_blob *cfg, int ctrl_index);
int32_t mk3_cfg_led_color(const struct mk3_cfg_blob *cfg, int ctrl_index);
int32_t mk3_cfg_led_press_color(const struct mk3_cfg_blob *cfg, int ctrl_index);
int32_t mk3_cfg_nav_led(const struct mk3_cfg_blob *cfg, int dir);
int32_t mk3_cfg_strip_led(const struct mk3_cfg_blob *cfg, int left);
/* Effective note/CC for a control (override or mk3d default). */
int32_t mk3_cfg_note_or_cc(const struct mk3_cfg_blob *cfg, int ctrl_index);

#ifdef __cplusplus
}
#endif

#endif /* MK3_CFG_H */
