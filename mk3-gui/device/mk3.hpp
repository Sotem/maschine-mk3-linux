// mk3.hpp - Maschine MK3 protocol definitions (C++ side).
//
// Hardware-facing constants live in the shared mk3_core.h (also compiled into
// the kernel driver); this header aliases them into namespace mk3 and adds
// the GUI/vendor-only definitions (IC events, UAC2, DFU, feature reports,
// displays). All values verified against live hardware; see
// driver/protocol.md.
#pragma once

#include <cstdint>
#include <cstddef>

#include "mk3-core/mk3_core.h"

namespace mk3 {

// Device identity
inline constexpr uint16_t VID      = MK3_VID;
inline constexpr uint16_t PID      = MK3_PID;    // normal mode
inline constexpr uint16_t PID_DFU  = MK3_PID_DFU; // DFU runtime mode

// USB topology
inline constexpr unsigned IF_AUDIO_CONTROL = MK3_IF_AUDIO_CONTROL;
inline constexpr unsigned IF_AS_OUT        = MK3_IF_AS_OUT;
inline constexpr unsigned IF_AS_IN         = MK3_IF_AS_IN;
inline constexpr unsigned IF_MIDI          = MK3_IF_MIDI;
inline constexpr unsigned IF_HID           = MK3_IF_HID;
inline constexpr unsigned IF_DISPLAY       = MK3_IF_DISPLAY;
inline constexpr unsigned IF_DFU           = MK3_IF_DFU;

inline constexpr uint8_t EP_MIDI_IN  = MK3_EP_MIDI_IN;
inline constexpr uint8_t EP_MIDI_OUT = MK3_EP_MIDI_OUT;
inline constexpr uint8_t EP_DISPLAY  = 0x04;

// USB-MIDI cables (vendor semantics)
inline constexpr uint8_t CABLE_EXT  = MK3_CABLE_EXT;
inline constexpr uint8_t CABLE_CTRL = MK3_CABLE_CTRL;
inline constexpr uint8_t CABLE_MAX  = 16;
inline constexpr size_t  MIDI_PKTSZ = MK3_MIDI_PKTSZ;

// CIN -> number of meaningful bytes (as implemented by nimc3usb.sys)
inline int cin_bytes(uint8_t cin) { return mk3_cin_bytes(cin); }

// IC events (vendor kernel -> user-mode notifications)
inline constexpr uint8_t IC_CLASS_EVENT  = 0x45;  // 'E'
inline constexpr uint8_t IC_TYPE_CTRL_MIDI = 0x07;

#pragma pack(push, 1)
struct ic_event {
    uint64_t context;
    uint8_t  type;
    uint8_t  count;
    uint16_t length;
    uint8_t  payload[255];
};
#pragma pack(pop)

// UAC2 class-specific requests (clock source, bClockID = 2 on fw 1.4.5)
inline constexpr uint8_t  UAC2_REQ_CUR      = 0x01;
inline constexpr uint8_t  UAC2_REQ_RANGE    = 0x02;
inline constexpr uint8_t  UAC2_REQ_MEM      = 0x03;
inline constexpr uint16_t UAC2_CTL_SAMFREQ  = 0x0100;
inline constexpr uint8_t  CLOCK_SOURCE_ID   = 2;

// DFU 1.10
inline constexpr uint8_t DFU_DETACH    = 0x00;
inline constexpr uint8_t DFU_DNLOAD    = 0x01;
inline constexpr uint8_t DFU_UPLOAD    = 0x02;
inline constexpr uint8_t DFU_GETSTATUS = 0x03;
inline constexpr uint8_t DFU_CLRSTATUS = 0x04;
inline constexpr uint8_t DFU_GETSTATE  = 0x05;
inline constexpr uint8_t DFU_ABORT     = 0x06;

struct dfu_status {
    uint8_t state;
    uint8_t poll_timeout;
    uint8_t status;
    uint8_t iString;
};

// HID input report 0x01 - control surface state (42 bytes, on change only)
inline constexpr size_t R1_SIZE       = MK3_R1_SIZE;
inline constexpr size_t R1_BUTTONS    = MK3_R1_BUTTONS;
inline constexpr size_t R1_NIBBLE     = MK3_R1_NIBBLE;
inline constexpr size_t R1_ENCODERS   = MK3_R1_ENCODERS;
inline constexpr size_t R1_STRIP      = MK3_R1_STRIP;
inline constexpr size_t R1_AUDIO      = MK3_R1_AUDIO;
inline constexpr int    BUTTON_COUNT  = MK3_BUTTON_COUNT;
inline constexpr int    KNOB_COUNT   = MK3_KNOB_COUNT;
inline constexpr int    KNOB_MAX      = MK3_KNOB_MAX;

// HID input report 0x02 - pad events (64 bytes)
inline constexpr size_t R2_SIZE       = MK3_R2_SIZE;
inline constexpr int    PAD_COUNT     = MK3_PAD_COUNT;
inline constexpr uint8_t PAD_RELEASE  = MK3_PAD_RELEASE;

// HID output report 0x80 - button LEDs (1 + 62 bytes)
inline constexpr size_t R80_SIZE = MK3_R80_SIZE;
inline constexpr int LED_CHANNEL     = MK3_LED_CHANNEL;
inline constexpr int LED_PLUGIN      = MK3_LED_PLUGIN;
inline constexpr int LED_ARRANGER    = MK3_LED_ARRANGER;
inline constexpr int LED_MIXER       = MK3_LED_MIXER;
inline constexpr int LED_BROWSER     = MK3_LED_BROWSER;
inline constexpr int LED_SAMPLING    = MK3_LED_SAMPLING;
inline constexpr int LED_LEFT_ARROW  = MK3_LED_LEFT_ARROW;
inline constexpr int LED_RIGHT_ARROW = MK3_LED_RIGHT_ARROW;
inline constexpr int LED_FILE        = MK3_LED_FILE;
inline constexpr int LED_SETTINGS    = MK3_LED_SETTINGS;
inline constexpr int LED_AUTO        = MK3_LED_AUTO;
inline constexpr int LED_MACRO       = MK3_LED_MACRO;
inline constexpr int LED_SCREEN_BTN0 = MK3_LED_SCREEN_BTN0;
inline constexpr int LED_VOLUME      = MK3_LED_VOLUME;
inline constexpr int LED_SWING       = MK3_LED_SWING;
inline constexpr int LED_NOTEREPEAT  = MK3_LED_NOTEREPEAT;
inline constexpr int LED_TEMPO       = MK3_LED_TEMPO;
inline constexpr int LED_LOCK        = MK3_LED_LOCK;
inline constexpr int LED_PITCH       = MK3_LED_PITCH;
inline constexpr int LED_MOD         = MK3_LED_MOD;
inline constexpr int LED_PERFORM     = MK3_LED_PERFORM;
inline constexpr int LED_NOTES       = MK3_LED_NOTES;
inline constexpr int LED_COLOR_A     = MK3_LED_COLOR_A;
inline constexpr int LED_RESTART     = MK3_LED_RESTART;
inline constexpr int LED_ERASE       = MK3_LED_ERASE;
inline constexpr int LED_TAP         = MK3_LED_TAP;
inline constexpr int LED_FOLLOW      = MK3_LED_FOLLOW;
inline constexpr int LED_PLAY        = MK3_LED_PLAY;
inline constexpr int LED_RECORD      = MK3_LED_RECORD;
inline constexpr int LED_STOP        = MK3_LED_STOP;
inline constexpr int LED_SHIFT       = MK3_LED_SHIFT;
inline constexpr int LED_FIXEDVEL    = MK3_LED_FIXEDVEL;
inline constexpr int LED_PADMODE     = MK3_LED_PADMODE;
inline constexpr int LED_KEYBOARD    = MK3_LED_KEYBOARD;
inline constexpr int LED_CHORDS      = MK3_LED_CHORDS;
inline constexpr int LED_STEP        = MK3_LED_STEP;
inline constexpr int LED_SCENE       = MK3_LED_SCENE;
inline constexpr int LED_PATTERN     = MK3_LED_PATTERN;
inline constexpr int LED_EVENTS      = MK3_LED_EVENTS;
inline constexpr int LED_VARIATION   = MK3_LED_VARIATION;
inline constexpr int LED_DUPLICATE   = MK3_LED_DUPLICATE;
inline constexpr int LED_SELECT      = MK3_LED_SELECT;
inline constexpr int LED_SOLO        = MK3_LED_SOLO;
inline constexpr int LED_MUTE        = MK3_LED_MUTE;
inline constexpr int LED_ENC_TOP     = MK3_LED_ENC_TOP;
inline constexpr int LED_ENC_LEFT    = MK3_LED_ENC_LEFT;
inline constexpr int LED_ENC_RIGHT   = MK3_LED_ENC_RIGHT;
inline constexpr int LED_ENC_BOTTOM  = MK3_LED_ENC_BOTTOM;

// monochrome brightness values
inline constexpr uint8_t BRIGHT_OFF     = MK3_BRIGHT_OFF;
inline constexpr uint8_t BRIGHT_DIM     = MK3_BRIGHT_DIM;
inline constexpr uint8_t BRIGHT_VERYDIM = MK3_BRIGHT_VERYDIM;
inline constexpr uint8_t BRIGHT_ON      = MK3_BRIGHT_ON;
inline constexpr uint8_t BRIGHT_BRIGHT  = MK3_BRIGHT_BRIGHT;

// color palette (color slots only)
inline constexpr uint8_t COLOR_OFF        = MK3_COLOR_OFF;
inline constexpr uint8_t COLOR_DARKGREY   = MK3_COLOR_DARKGREY;
inline constexpr uint8_t COLOR_GREY       = MK3_COLOR_GREY;
inline constexpr uint8_t COLOR_WHITE      = MK3_COLOR_WHITE;
inline constexpr uint8_t COLOR_ROSE       = MK3_COLOR_ROSE;
inline constexpr uint8_t COLOR_RED        = MK3_COLOR_RED;
inline constexpr uint8_t COLOR_DIMRED     = MK3_COLOR_DIMRED;
inline constexpr uint8_t COLOR_AMBER      = MK3_COLOR_AMBER;
inline constexpr uint8_t COLOR_DIMAMBER   = MK3_COLOR_DIMAMBER;
inline constexpr uint8_t COLOR_LIME       = MK3_COLOR_LIME;
inline constexpr uint8_t COLOR_DIMLIME    = MK3_COLOR_DIMLIME;
inline constexpr uint8_t COLOR_GREEN      = MK3_COLOR_GREEN;
inline constexpr uint8_t COLOR_DIMGREEN   = MK3_COLOR_DIMGREEN;
inline constexpr uint8_t COLOR_SPRING     = MK3_COLOR_SPRING;
inline constexpr uint8_t COLOR_DIMSPRING  = MK3_COLOR_DIMSPRING;
inline constexpr uint8_t COLOR_TURQ       = MK3_COLOR_TURQ;
inline constexpr uint8_t COLOR_DIMTURQ    = MK3_COLOR_DIMTURQ;
inline constexpr uint8_t COLOR_SKY        = MK3_COLOR_SKY;
inline constexpr uint8_t COLOR_DIMSKY     = MK3_COLOR_DIMSKY;
inline constexpr uint8_t COLOR_BLUE       = MK3_COLOR_BLUE;
inline constexpr uint8_t COLOR_DIMBLUE    = MK3_COLOR_DIMBLUE;
inline constexpr uint8_t COLOR_MAGENTA    = MK3_COLOR_MAGENTA;
inline constexpr uint8_t COLOR_DIMMAGENTA = MK3_COLOR_DIMMAGENTA;
inline constexpr uint8_t COLOR_PINK       = MK3_COLOR_PINK;
inline constexpr uint8_t COLOR_DIMPINK    = MK3_COLOR_DIMPINK;
inline constexpr uint8_t COLOR_ORANGE     = MK3_COLOR_ORANGE;
inline constexpr uint8_t COLOR_DIMORANGE  = MK3_COLOR_DIMORANGE;
inline constexpr uint8_t COLOR_PURPLE     = MK3_COLOR_PURPLE;
inline constexpr uint8_t COLOR_DIMPURPLE  = MK3_COLOR_DIMPURPLE;
inline constexpr uint8_t COLOR_PEACH      = MK3_COLOR_PEACH;
inline constexpr uint8_t COLOR_YELLOW     = MK3_COLOR_YELLOW;
inline constexpr uint8_t COLOR_DIMYELLOW  = MK3_COLOR_DIMYELLOW;

// HID output report 0x81 - touch strip + pad colors (1 + 41 bytes)
inline constexpr size_t R81_SIZE         = MK3_R81_SIZE;
inline constexpr int    STRIP_LED_COUNT  = MK3_STRIP_LED_COUNT;
inline constexpr int    PAD_LED_BASE     = MK3_PAD_LED_BASE;

// pad slot order in report 0x81 matches the input pad index (0 = top-left);
// verified on hardware: slot 0 drives the top-left pad
inline constexpr int pad_led_slot_order[PAD_COUNT] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
};

// HID feature reports (control endpoint)
inline constexpr uint8_t FR_PADCAL      = 0xD0;
inline constexpr uint8_t FR_UNIQUEID    = 0xD8;
inline constexpr uint8_t FR_SERIAL      = 0xD9;
inline constexpr uint8_t FR_PADCAL_A    = 0xDA;
inline constexpr uint8_t FR_PADCAL_B    = 0xDB;
inline constexpr uint8_t FR_CONFIG      = 0xF0;
inline constexpr uint8_t FR_STRIPCFG    = 0xF2;
inline constexpr uint8_t FR_DISPLAY_L   = 0xF8;
inline constexpr uint8_t FR_DISPLAY_R   = 0xF9;
inline constexpr uint8_t FR_CALTABLE_1  = 0xFE;
inline constexpr uint8_t FR_CALTABLE_2  = 0xFF;
inline constexpr int     FR_DISP_W       = 0;
inline constexpr int     FR_DISP_H       = 2;
inline constexpr int     FR_DISP_BRIGHT  = 6;
inline constexpr int     FR_DISP_CONTRAST = 7;

// Screens
inline constexpr int SCREEN_W     = 480;
inline constexpr int SCREEN_H     = 272;
inline constexpr int SCREEN_COUNT = 2;

// Display command stream (interface 5, bulk OUT ep 0x04); accepted but not
// rendered on fw 1.4.5 while the standalone UI is shown.
inline constexpr uint8_t DISP_HDR_MAGIC  = 0x84;
inline constexpr uint8_t DISP_HDR_BYTE3  = 0x60;
inline constexpr uint8_t DISP_CMD_PIXELS = 0x02;
inline constexpr uint8_t DISP_CMD_BLIT   = 0x03;
inline constexpr uint8_t DISP_CMD_EOF    = 0x40;

} // namespace mk3
