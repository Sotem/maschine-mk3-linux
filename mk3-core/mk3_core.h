/* mk3_core.h - Maschine MK3 protocol constants and control table.
 *
 * Freestanding C shared by the mk3-gui application and the mk3 kernel
 * driver, so the mapping, palette, and LED rendering cannot drift between
 * the two. No libc, no allocation: everything is constant data or pure
 * functions.
 *
 * Values verified against live hardware; see driver/protocol.md.
 */
#ifndef MK3_CORE_H
#define MK3_CORE_H

#ifdef __KERNEL__
#include <linux/types.h>
#include <linux/stddef.h>
#include <linux/kernel.h>
/* fixed-width typedefs for the kernel build (no stdint.h there) */
typedef u8  uint8_t;
typedef u16 uint16_t;
typedef u32 uint32_t;
typedef s16 int16_t;
typedef s32 int32_t;
#else
#include <stdint.h>
#include <stddef.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ---- device identity / USB topology ---- */
#define MK3_VID            0x17CC
#define MK3_PID            0x1600   /* normal mode */
#define MK3_PID_DFU        0x1602   /* DFU runtime mode */

#define MK3_IF_AUDIO_CONTROL 0
#define MK3_IF_AS_OUT        1
#define MK3_IF_AS_IN         2
#define MK3_IF_MIDI          3       /* bulk IN 0x82 / OUT 0x02 */
#define MK3_IF_HID           4       /* interrupt 0x83/0x03 */
#define MK3_IF_DISPLAY       5
#define MK3_IF_DFU           6

#define MK3_EP_MIDI_IN       0x82
#define MK3_EP_MIDI_OUT      0x02
#define MK3_MIDI_PKTSZ       4

/* USB-MIDI cables (vendor semantics) */
#define MK3_CABLE_EXT       0        /* rear DIN jacks */
#define MK3_CABLE_CTRL      1        /* control surface in device MIDI mode */

/* ---- HID input report 0x01 (42 bytes, on change only) ---- */
#define MK3_R1_SIZE         42
#define MK3_R1_BUTTONS      1        /* [1..10] 80 button bits */
#define MK3_R1_NIBBLE       11       /* low nibble: 4D-encoder rotation */
#define MK3_R1_ENCODERS     12       /* [12..27] 8 x uint16 LE, 0..999 */
#define MK3_R1_STRIP        28       /* [28..33] pos16, pos1024, rsv */
#define MK3_R1_AUDIO        36       /* [36..41] mic, phones, line */
#define MK3_BUTTON_COUNT    80
#define MK3_KNOB_COUNT      8
#define MK3_KNOB_MAX        999

/* ---- HID input report 0x02 (64 bytes) ---- */
#define MK3_R2_SIZE         64
#define MK3_PAD_COUNT       16
#define MK3_PAD_RELEASE     0x40     /* byte2 on release, byte3 = 0 */

/* ---- HID output report 0x80 (1 + 62 bytes): button LEDs ---- */
#define MK3_R80_SIZE        63
#define MK3_LED_CHANNEL      0
#define MK3_LED_PLUGIN       1
#define MK3_LED_ARRANGER     2
#define MK3_LED_MIXER        3
#define MK3_LED_BROWSER      4
#define MK3_LED_SAMPLING     5
#define MK3_LED_LEFT_ARROW   6
#define MK3_LED_RIGHT_ARROW  7
#define MK3_LED_FILE         8
#define MK3_LED_SETTINGS      9
#define MK3_LED_AUTO        10
#define MK3_LED_MACRO       11
#define MK3_LED_SCREEN_BTN0 12       /* [12..19] 8 screen buttons */
#define MK3_LED_VOLUME      20
#define MK3_LED_SWING       21
#define MK3_LED_NOTEREPEAT  22
#define MK3_LED_TEMPO       23
#define MK3_LED_LOCK        24
#define MK3_LED_PITCH       25
#define MK3_LED_MOD         26
#define MK3_LED_PERFORM     27
#define MK3_LED_NOTES       28
#define MK3_LED_COLOR_A     29       /* [29..36] A..H color slots */
#define MK3_LED_RESTART     37
#define MK3_LED_ERASE       38
#define MK3_LED_TAP         39
#define MK3_LED_FOLLOW      40
#define MK3_LED_PLAY        41
#define MK3_LED_RECORD      42
#define MK3_LED_STOP        43
#define MK3_LED_SHIFT       44
#define MK3_LED_FIXEDVEL    45
#define MK3_LED_PADMODE     46
#define MK3_LED_KEYBOARD    47
#define MK3_LED_CHORDS      48
#define MK3_LED_STEP        49
#define MK3_LED_SCENE       50
#define MK3_LED_PATTERN     51
#define MK3_LED_EVENTS      52
#define MK3_LED_VARIATION   53
#define MK3_LED_DUPLICATE   54
#define MK3_LED_SELECT      55
#define MK3_LED_SOLO        56
#define MK3_LED_MUTE        57
#define MK3_LED_ENC_TOP     58       /* [58..61] 4D-encoder ring */
#define MK3_LED_ENC_LEFT    59
#define MK3_LED_ENC_RIGHT   60
#define MK3_LED_ENC_BOTTOM  61

/* monochrome brightness values */
#define MK3_BRIGHT_OFF       0
#define MK3_BRIGHT_DIM       4
#define MK3_BRIGHT_VERYDIM   5
#define MK3_BRIGHT_ON        6
#define MK3_BRIGHT_BRIGHT    7

/* color palette (color slots only) */
#define MK3_COLOR_OFF         0
#define MK3_COLOR_DARKGREY   76
#define MK3_COLOR_GREY       77
#define MK3_COLOR_WHITE      78
#define MK3_COLOR_ROSE        7
#define MK3_COLOR_RED         6
#define MK3_COLOR_DIMRED      5
#define MK3_COLOR_AMBER      14
#define MK3_COLOR_DIMAMBER   13
#define MK3_COLOR_LIME       34
#define MK3_COLOR_DIMLIME    33
#define MK3_COLOR_GREEN      30
#define MK3_COLOR_DIMGREEN   29
#define MK3_COLOR_SPRING     26
#define MK3_COLOR_DIMSPRING  25
#define MK3_COLOR_TURQ       31
#define MK3_COLOR_DIMTURQ    27
#define MK3_COLOR_SKY        38
#define MK3_COLOR_DIMSKY     37
#define MK3_COLOR_BLUE       42
#define MK3_COLOR_DIMBLUE    45
#define MK3_COLOR_MAGENTA    58
#define MK3_COLOR_DIMMAGENTA 57
#define MK3_COLOR_PINK       62
#define MK3_COLOR_DIMPINK    61
#define MK3_COLOR_ORANGE     10
#define MK3_COLOR_DIMORANGE   9
#define MK3_COLOR_PURPLE     50
#define MK3_COLOR_DIMPURPLE  53
#define MK3_COLOR_PEACH      11
#define MK3_COLOR_YELLOW     22
#define MK3_COLOR_DIMYELLOW 21

/* ---- HID output report 0x81 (1 + 41 bytes): strip + pad LEDs ---- */
#define MK3_R81_SIZE        42
#define MK3_STRIP_LED_COUNT 25       /* data [0..24] */
#define MK3_PAD_LED_BASE   25        /* data [25..40], top row first */

/* pad slot order in report 0x81 matches the input pad index (0 = top-left) */
static const uint8_t mk3_pad_led_slot_order[MK3_PAD_COUNT] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
};

/* CIN -> number of meaningful bytes (as implemented by nimc3usb.sys) */
static inline int mk3_cin_bytes(uint8_t cin)
{
    switch (cin) {
    case 0x0: case 0x1: return 0;
    case 0x2: return 2;
    case 0x5: return 1;
    case 0x6: return 2;
    case 0xF: return 1;
    default:   return 3;
    }
}

/* ---- control kinds ---- */
#define MK3_K_BUTTON 0
#define MK3_K_KNOB   1
#define MK3_K_PAD    2
#define MK3_K_ENCODER 3
#define MK3_K_STRIP  4

/* evdev codes (numeric; see linux/input-event-codes.h). Buttons use
 * BTN_TRIGGER_HAPPY0.. in table order, then BTN_A.., with natural codes
 * for PLAY/STOP/RECORD/arrows; pads use keypad codes; knobs/strip are ABS
 * axes; encoder rotation is REL_HWHEEL. */
#define MK3_EV_KEY_LEFT         105
#define MK3_EV_KEY_RIGHT        106
#define MK3_EV_KEY_STOP         128
#define MK3_EV_KEY_RECORD       167
#define MK3_EV_KEY_PLAY         207
#define MK3_EV_BTN_HAPPY0       0x2c0
#define MK3_EV_BTN_A            0x130
#define MK3_EV_BTN_B            0x131
#define MK3_EV_BTN_C            0x132
#define MK3_EV_BTN_X            0x133
#define MK3_EV_BTN_Y            0x134
#define MK3_EV_BTN_TL           0x136
#define MK3_EV_BTN_TR           0x137
#define MK3_EV_BTN_TL2          0x138
#define MK3_EV_BTN_TR2          0x139
#define MK3_EV_BTN_SELECT       0x13a
#define MK3_EV_BTN_START        0x13b
#define MK3_EV_BTN_MODE         0x13c
#define MK3_EV_BTN_THUMBL       0x13d
#define MK3_EV_BTN_STYLUS       0x14b
#define MK3_EV_KEY_KPASTERISK   55
#define MK3_EV_KEY_KP7          71
#define MK3_EV_KEY_KP8          72
#define MK3_EV_KEY_KP9          73
#define MK3_EV_KEY_KPMINUS      74
#define MK3_EV_KEY_KP4          75
#define MK3_EV_KEY_KP5          76
#define MK3_EV_KEY_KP6          77
#define MK3_EV_KEY_KPPLUS       78
#define MK3_EV_KEY_KP1          79
#define MK3_EV_KEY_KP2          80
#define MK3_EV_KEY_KP3          81
#define MK3_EV_KEY_KP0          82
#define MK3_EV_KEY_KPDOT        83
#define MK3_EV_KEY_KPENTER      96
#define MK3_EV_KEY_KPSLASH      98
#define MK3_EV_ABS_X            0x00
#define MK3_EV_ABS_Y            0x01
#define MK3_EV_ABS_Z            0x02
#define MK3_EV_ABS_RX           0x03
#define MK3_EV_ABS_RY           0x04
#define MK3_EV_ABS_RZ           0x05
#define MK3_EV_ABS_THROTTLE     0x06
#define MK3_EV_ABS_RUDDER       0x07
#define MK3_EV_ABS_WHEEL        0x08
#define MK3_EV_REL_HWHEEL       0x06

struct mk3_control {
    const char *name;   /* identity key (config, LED state, hit-testing) */
    const char *label;  /* display text ('\n' separates lines) */
    int16_t bit;        /* HID report 0x01 button bit, -1 if none/unverified */
    int16_t led_slot;   /* report 0x80 slot, -1 if none */
    uint8_t kind;       /* MK3_K_* */
    uint8_t aux;        /* pad: index 0-15 (top-left=0); knob: 0-7; else 0 */
    uint16_t evdev;     /* key code (buttons/pads) or ABS/REL axis */
};

/* The single source of truth for the control list: the mk3 kernel driver
 * and the mk3-gui application both expand this list. Column order:
 * name, label, bit, led_slot, kind, aux, evdev. */
#define MK3_CONTROL_TABLE(X) \
    X("CHANNEL", "CHANNEL\nMidi", 56, 0, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 0) \
    X("PLUG-IN", "PLUGIN\nInstance", 53, 1, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 1) \
    X("ARRANGER", "ARRANGER", 57, 2, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 2) \
    X("MIXER", "MIXER", 52, 3, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 3) \
    X("BROWSER", "BROWSER\n+Plug-in", 58, 4, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 4) \
    X("SAMPLING", "SAMPLING", 51, 5, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 5) \
    X("LEFT_ARROW", "LEFT", 59, 6, MK3_K_BUTTON, 0, MK3_EV_KEY_LEFT) \
    X("RIGHT_ARROW", "RIGHT", 50, 7, MK3_K_BUTTON, 0, MK3_EV_KEY_RIGHT) \
    X("FILE", "FILE\nSave", 60, 8, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 6) \
    X("SETTINGS", "SETTINGS", 49, 9, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 7) \
    X("AUTO", "AUTO", 61, 10, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 8) \
    X("MACRO", "MACRO\nSet", 48, 11, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 9) \
    X("DISPLAY_L1", "DISPLAY_L1", 64, 12, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 10) \
    X("DISPLAY_L2", "DISPLAY_L2", 65, 13, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 11) \
    X("DISPLAY_L3", "DISPLAY_L3", 66, 14, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 12) \
    X("DISPLAY_L4", "DISPLAY_L4", 67, 15, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 13) \
    X("DISPLAY_R1", "DISPLAY_R1", 68, 16, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 14) \
    X("DISPLAY_R2", "DISPLAY_R2", 69, 17, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 15) \
    X("DISPLAY_R3", "DISPLAY_R3", 70, 18, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 16) \
    X("DISPLAY_R4", "DISPLAY_R4", 7, 19, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 17) \
    X("VOLUME", "VOLUME\n[Velocity]", 17, 20, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 18) \
    X("NOTE_REPEAT", "NOTE REPEAT\nArp", 20, 22, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 19) \
    X("SWING", "SWING\n[Position]", 18, 21, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 20) \
    X("LOCK", "LOCK\nExt Lock", 21, 24, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 21) \
    X("TEMPO", "TEMPO\n[Tune]", 19, 23, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 22) \
    X("FIXED_VEL", "FIXED VEL\n16 Vel", 28, 45, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 23) \
    X("PAD_MODE", "PAD MODE", 24, 46, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 24) \
    X("KEYBOARD", "KEYBOARD", 25, 47, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 25) \
    X("CHORDS", "CHORDS", 26, 48, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 26) \
    X("STEP", "STEP", 27, 49, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 27) \
    X("SCENE", "SCENE\nSelection", 29, 50, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 28) \
    X("PATTERN", "PATTERN", 30, 51, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 29) \
    X("EVENTS", "EVENTS", 31, 52, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 30) \
    X("VARIATION", "VARIATION\nNavigate", -1, 53, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 31) \
    X("DUPLICATE", "DUPLICATE\nDouble", 34, 54, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 32) \
    X("SELECT", "SELECT", 35, 55, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 33) \
    X("SOLO", "SOLO", 36, 56, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 34) \
    X("MUTE", "MUTE\nChoke", 37, 57, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 35) \
    X("PITCH", "PITCH", 38, 25, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 36) \
    X("MOD", "MOD", 39, 26, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 37) \
    X("PERFORM", "PERFORM\nFx Select", 40, 27, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 38) \
    X("NOTES", "NOTES", 16, 28, MK3_K_BUTTON, 0, MK3_EV_BTN_HAPPY0 + 39) \
    X("RESTART", "RESTART\nLoop", 41, 37, MK3_K_BUTTON, 0, MK3_EV_BTN_A) \
    X("ERASE", "ERASE\nReplace", 42, 38, MK3_K_BUTTON, 0, MK3_EV_BTN_B) \
    X("TAP", "TAP\nMetro", 43, 39, MK3_K_BUTTON, 0, MK3_EV_BTN_C) \
    X("FOLLOW", "FOLLOW\nGrid", 44, 40, MK3_K_BUTTON, 0, MK3_EV_BTN_X) \
    X("PLAY", "PLAY", 45, 41, MK3_K_BUTTON, 0, MK3_EV_KEY_PLAY) \
    X("RECORD", "REC\nCount-in", 46, 42, MK3_K_BUTTON, 0, MK3_EV_KEY_RECORD) \
    X("STOP", "STOP", 47, 43, MK3_K_BUTTON, 0, MK3_EV_KEY_STOP) \
    X("SHIFT", "SHIFT", 6, 44, MK3_K_BUTTON, 0, MK3_EV_BTN_Y) \
    X("GROUP_A", "A", -1, 29, MK3_K_BUTTON, 0, MK3_EV_BTN_TL) \
    X("GROUP_B", "B", -1, 30, MK3_K_BUTTON, 0, MK3_EV_BTN_TR) \
    X("GROUP_C", "C", -1, 31, MK3_K_BUTTON, 0, MK3_EV_BTN_TL2) \
    X("GROUP_D", "D", -1, 32, MK3_K_BUTTON, 0, MK3_EV_BTN_TR2) \
    X("GROUP_E", "E", -1, 33, MK3_K_BUTTON, 0, MK3_EV_BTN_SELECT) \
    X("GROUP_F", "F", -1, 34, MK3_K_BUTTON, 0, MK3_EV_BTN_START) \
    X("GROUP_G", "G", -1, 35, MK3_K_BUTTON, 0, MK3_EV_BTN_MODE) \
    X("GROUP_H", "H", -1, 36, MK3_K_BUTTON, 0, MK3_EV_BTN_THUMBL) \
    X("NAV_ENCODER", "NAV_ENCODER", 0, 58, MK3_K_ENCODER, 0, MK3_EV_BTN_STYLUS) \
    X("KNOB_1", "KNOB_1", 79, -1, MK3_K_KNOB, 0, MK3_EV_ABS_X) \
    X("KNOB_2", "KNOB_2", 78, -1, MK3_K_KNOB, 1, MK3_EV_ABS_Y) \
    X("KNOB_3", "KNOB_3", 77, -1, MK3_K_KNOB, 2, MK3_EV_ABS_Z) \
    X("KNOB_4", "KNOB_4", 76, -1, MK3_K_KNOB, 3, MK3_EV_ABS_RX) \
    X("KNOB_5", "KNOB_5", 75, -1, MK3_K_KNOB, 4, MK3_EV_ABS_RY) \
    X("KNOB_6", "KNOB_6", 74, -1, MK3_K_KNOB, 5, MK3_EV_ABS_RZ) \
    X("KNOB_7", "KNOB_7", 73, -1, MK3_K_KNOB, 6, MK3_EV_ABS_THROTTLE) \
    X("KNOB_8", "KNOB_8", 72, -1, MK3_K_KNOB, 7, MK3_EV_ABS_RUDDER) \
    X("PAD_13", "13 SEMITONE -", -1, -1, MK3_K_PAD, 0, MK3_EV_KEY_KPDOT) \
    X("PAD_14", "14 SEMITONE +", -1, -1, MK3_K_PAD, 1, MK3_EV_KEY_KPENTER) \
    X("PAD_15", "15 OCTAVE -", -1, -1, MK3_K_PAD, 2, MK3_EV_KEY_KPASTERISK) \
    X("PAD_16", "16 OCTAVE +", -1, -1, MK3_K_PAD, 3, MK3_EV_KEY_KPSLASH) \
    X("PAD_9", "9 CLEAR", -1, -1, MK3_K_PAD, 4, MK3_EV_KEY_KP9) \
    X("PAD_10", "10 CLEAR AUTO", -1, -1, MK3_K_PAD, 5, MK3_EV_KEY_KP0) \
    X("PAD_11", "11 COPY", -1, -1, MK3_K_PAD, 6, MK3_EV_KEY_KPMINUS) \
    X("PAD_12", "12 PASTE", -1, -1, MK3_K_PAD, 7, MK3_EV_KEY_KPPLUS) \
    X("PAD_5", "5 QUANTIZE", -1, -1, MK3_K_PAD, 8, MK3_EV_KEY_KP5) \
    X("PAD_6", "6 QUANTIZE 50%", -1, -1, MK3_K_PAD, 9, MK3_EV_KEY_KP6) \
    X("PAD_7", "7 NUDGE <", -1, -1, MK3_K_PAD, 10, MK3_EV_KEY_KP7) \
    X("PAD_8", "8 NUDGE >", -1, -1, MK3_K_PAD, 11, MK3_EV_KEY_KP8) \
    X("PAD_1", "1 UNDO", -1, -1, MK3_K_PAD, 12, MK3_EV_KEY_KP1) \
    X("PAD_2", "2 REDO", -1, -1, MK3_K_PAD, 13, MK3_EV_KEY_KP2) \
    X("PAD_3", "3 STEP UNDO", -1, -1, MK3_K_PAD, 14, MK3_EV_KEY_KP3) \
    X("PAD_4", "4 STEP REDO", -1, -1, MK3_K_PAD, 15, MK3_EV_KEY_KP4) \
    X("TOUCH_STRIP", "TOUCH_STRIP", -1, -1, MK3_K_STRIP, 0, MK3_EV_ABS_WHEEL) \
    /* X() rows above: one per control, keep in sync with mk3_controls[] */

/* number of controls (each row expands to +1) */
#define MK3_COUNT_(...) +1
#define MK3_CONTROL_COUNT (0 MK3_CONTROL_TABLE(MK3_COUNT_))

/* row expander shared by the C definition and the C++ constexpr table */
#define MK3_ROW_INIT(name, label, bit, led_slot, kind, aux, evdev) \
    { name, label, bit, led_slot, kind, aux, evdev },

#ifdef __cplusplus
/* C++: usable in constexpr contexts (zipped with GUI-only data). Internal
 * linkage per TU: the C translation unit owns the external definition. */
static constexpr struct mk3_control mk3_controls[MK3_CONTROL_COUNT] = {
    MK3_CONTROL_TABLE(MK3_ROW_INIT)
};
#else
extern const struct mk3_control mk3_controls[];
#endif

/* index of a control by name, or -1 (no libc strcmp in kernel builds) */
int mk3_control_index(const char *name);
/* index of the control with the given kind and aux (pad/knob), or -1 */
int mk3_control_index_of(uint8_t kind, uint8_t aux);
static inline int mk3_streq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

#ifdef __cplusplus
}
#endif

#endif /* MK3_CORE_H */
