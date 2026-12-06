// layout.hpp - GUI-side control table: the shared mk3_core control list
// (single source of truth for names, bits, LED slots, kinds, evdev codes)
// zipped with the drawio-derived normalized rects used for vector rendering
// and hit-testing.
//
// Rects are normalized to the device body frame in maschine_mk3_layout.drawio
// (Frame object: x=130, y=560, w=569.68, h=520). control_rects[] MUST stay in
// the same order as mk3_core's MK3_CONTROL_TABLE.
//
// NOTE: the A-H group buttons have verified LED slots (29-36) but their input
// bits never fired in the labeling session (protocol.md: bits 8-15 unobserved);
// they are mapped with bit = -1 pending hardware verification.
#pragma once

#include <array>
#include <cstddef>
#include "../device/mk3.hpp"
#include "mk3-core/mk3_core.h"
#include "mk3-core/led_render.h"

namespace mk3 {

enum class kind { button, knob, pad, encoder, strip };
static_assert((int)kind::button == MK3_K_BUTTON && (int)kind::knob == MK3_K_KNOB &&
              (int)kind::pad == MK3_K_PAD && (int)kind::encoder == MK3_K_ENCODER &&
              (int)kind::strip == MK3_K_STRIP, "kind enum must match mk3_core");

struct rect { float x, y, w, h; };   // normalized within the device body

// Device body frame from the drawio (px). The widget draws the body at this
// aspect so normalized rects map to the drawio proportions exactly.
inline constexpr float BODY_W = 569.68f, BODY_H = 520.f;

// Grid anchors from maschine_mk3_layout.drawio (frame x=130, y=560, w=569.68,
// h=520). Controls that share a grid are derived from the anchors
// arithmetically, so their alignment relations hold exactly; the remaining
// controls use their literal drawio rects.
inline constexpr float PAD_X  = 0.531877518f, PAD_Y  = 0.48653847f;  // pad grid origin (433,813)
inline constexpr float PAD_W  = 0.0983007997f, PAD_H  = 0.107692309f; // pad size (56x56)
inline constexpr float PAD_DX = 0.112343773f, PAD_DY = 0.123076923f;  // pad pitch (64)
inline constexpr float PAD_BOT = PAD_Y + 3 * PAD_DY + PAD_H;          // pad grid bottom
// screens (device_widget.cpp draws from these same constants)
inline constexpr float SCR_X_L = 0.27032721f, SCR_X_R = 0.621401489f;  // (284,620) (484,620)
inline constexpr float SCR_Y   = 0.115384616f, SCR_W   = 0.310700744f, SCR_H = 0.176923081f; // 177x92
// display buttons under the screens: 4 per screen, 42x13 at pitch 49
inline constexpr float DB_X_L = 0.263305724f, DB_X_R = 0.607358515f;  // (280,578) (476,578)
inline constexpr float DB_Y   = 0.0346153863f, DB_W   = 0.0737256035f, DB_H = 0.0250000004f;
inline constexpr float DB_P   = 0.0860131979f;                        // pitch 49
// top-left 2x6 button grid: cols at x=147/197, width 42; small rows h=13,
// wide rows h=24 at y=578/606/638/670/691/712
inline constexpr float TL_X = 0.029841315f, TL_W = 0.0737256035f;
inline constexpr float TL_C2 = 0.117609888f;                          // second column (197)
inline constexpr float TL_SM_H = 0.0250000004f, TL_LG_H = 0.0461538471f; // small/wide row heights
inline constexpr float TL_Y0 = 0.0346153863f, TL_Y1 = 0.0884615406f, TL_Y2 = 0.15f;
inline constexpr float TL_Y3 = 0.211538464f, TL_Y4 = 0.251923084f, TL_Y5 = 0.292307705f;
// row of five above pads: y=784, h=13; FIXED_VEL in the center column, the
// other four exactly one pad wide on the pad column pitch
inline constexpr float BTN5_Y = 0.430769235f, BTN5_H = 0.0250000004f;
// knobs: 1x8 row of 27x27 circles at y=738, pitch 50; knobs 1-4 start at the
// left screen's left edge, 5-8 at the right screen's left edge
inline constexpr float KNOB_Y = 0.342307687f;
inline constexpr float KNOB_W = 0.0473950282f, KNOB_H = 0.0519230776f;
inline constexpr float KNOB_P = 0.0877685696f;                       // pitch 50
// parameter rows: two columns at x=247/297, width 42; rows at y=784.5/805.5/
// 826.5 (pitch 21), h=13; NOTE_REPEAT spans 34.5
inline constexpr float PR_X   = 0.205378458f, PR_X2  = 0.293147027f, PR_W = 0.0737256035f;
inline constexpr float PR_Y   = 0.431730777f, PR_H   = 0.0250000004f, PR_DY  = 0.0403846167f;
inline constexpr float PR_Y2  = 0.472115397f, PR_Y3   = 0.512499988f;
inline constexpr float NR_H   = 0.0663461536f;                        // NOTE_REPEAT height (34.5)
// 4D encoder: 47x47 at (171,789)
inline constexpr float ENC_X = 0.0719702318f, ENC_Y = 0.440384626f;
inline constexpr float ENC_W = 0.0825024545f, ENC_H = 0.0903846174f;
// center column left of the pads: x=376, width 42, 8 buttons over the pad
// grid height: pitch = PAD_DY/2, h = PAD_H - PAD_DY/2
inline constexpr float CC_X   = 0.431821376f, CC_W   = 0.0737256035f;
// left 4-column grid: all rows at x=148, width 42, pitch 50
inline constexpr float LX0  = 0.0315966867f;                         // left edge (148)
inline constexpr float LW   = 0.0737256035f;
inline constexpr float LP   = 0.0877685696f;                         // column pitch (50)
inline constexpr float LX1  = LX0 + 3 * LP + LW;                     // right edge (340)
inline constexpr float PITCH_Y  = 0.582692325f;                      // (863)
inline constexpr float TS_Y     = 0.634615362f, TS_H = 0.0461538471f; // touch strip (148,890,192x24)
inline constexpr float GA_Y     = 0.725000024f, GE_Y = 0.786538482f;  // group rows (937,969), h=24
inline constexpr float LG_H     = 0.0461538471f;                     // wide row height (24)
inline constexpr float RESTART_Y = 0.876923084f;                     // (1016), h=13
inline constexpr float PLAY_Y   = 0.917307675f, PLAY_H = 0.0461538471f; // (1037), h=24
inline constexpr float SOLO_BOT = PAD_Y + 3 * PAD_DY + (PAD_H - PAD_DY / 2); // SOLO bottom

struct control {
    const char* name;   // identity key (config, LED state, hit-testing)
    const char* label;  // display text from the drawio diagram
    int bit;            // HID report 0x01 button bit, -1 if none/unverified
    int led_slot;       // report 0x80 slot, -1 if none
    kind k;
    int aux;            // pad: index 0-15 (top-left=0); knob: 0-7; else 0
    int core_index;     // index into mk3_core's shared control table
    rect r;
};

// Normalized rects, in the exact order of mk3_core's MK3_CONTROL_TABLE.
inline constexpr rect control_rects[] = {
    // left grid, 2 cols x 6 rows
    {TL_X, TL_Y0, TL_W, TL_SM_H}, {TL_C2, TL_Y0, TL_W, TL_SM_H},
    {TL_X, TL_Y1, TL_W, TL_LG_H}, {TL_C2, TL_Y1, TL_W, TL_LG_H},
    {TL_X, TL_Y2, TL_W, TL_LG_H}, {TL_C2, TL_Y2, TL_W, TL_LG_H},
    {TL_X, TL_Y3, TL_W, TL_SM_H}, {TL_C2, TL_Y3, TL_W, TL_SM_H},
    {TL_X, TL_Y4, TL_W, TL_SM_H}, {TL_C2, TL_Y4, TL_W, TL_SM_H},
    {TL_X, TL_Y5, TL_W, TL_SM_H}, {TL_C2, TL_Y5, TL_W, TL_SM_H},
    // display buttons under the two screens
    {DB_X_L, DB_Y, DB_W, DB_H}, {DB_X_L + 1 * DB_P, DB_Y, DB_W, DB_H},
    {DB_X_L + 2 * DB_P, DB_Y, DB_W, DB_H}, {DB_X_L + 3 * DB_P, DB_Y, DB_W, DB_H},
    {DB_X_R, DB_Y, DB_W, DB_H}, {DB_X_R + 1 * DB_P, DB_Y, DB_W, DB_H},
    {DB_X_R + 2 * DB_P, DB_Y, DB_W, DB_H}, {DB_X_R + 3 * DB_P, DB_Y, DB_W, DB_H},
    // parameter section
    {PR_X, PR_Y, PR_W, PR_H}, {PR_X2, 0.430769235f, PR_W, NR_H},
    {PR_X, PR_Y2, PR_W, PR_H}, {PR_X2, PR_Y3, PR_W, PR_H},
    {PR_X, PR_Y3, PR_W, PR_H},
    // row of five above the pads
    {CC_X, BTN5_Y, CC_W, BTN5_H}, {PAD_X, BTN5_Y, PAD_W, BTN5_H},
    {PAD_X + PAD_DX, BTN5_Y, PAD_W, BTN5_H}, {PAD_X + 2 * PAD_DX, BTN5_Y, PAD_W, BTN5_H},
    {PAD_X + 3 * PAD_DX, BTN5_Y, PAD_W, BTN5_H},
    // center column left of the pads
    {CC_X, PAD_Y, CC_W, PAD_H - PAD_DY / 2}, {CC_X, PAD_Y + PAD_DY / 2, CC_W, PAD_H - PAD_DY / 2},
    {CC_X, PAD_Y + PAD_DY, CC_W, PAD_H - PAD_DY / 2},
    {CC_X, PAD_Y + 3 * PAD_DY / 2, CC_W, PAD_H - PAD_DY / 2},
    {CC_X, PAD_Y + 2 * PAD_DY, CC_W, PAD_H - PAD_DY / 2},
    {CC_X, PAD_Y + 5 * PAD_DY / 2, CC_W, PAD_H - PAD_DY / 2},
    {CC_X, PAD_Y + 3 * PAD_DY, CC_W, PAD_H - PAD_DY / 2},
    {CC_X, PAD_Y + 7 * PAD_DY / 2, CC_W, PAD_H - PAD_DY / 2},
    // PITCH/MOD/PERFORM/NOTES row
    {LX0, PITCH_Y, LW, BTN5_H}, {LX0 + LP, PITCH_Y, LW, BTN5_H},
    {LX0 + 2 * LP, PITCH_Y, LW, BTN5_H}, {LX0 + 3 * LP, PITCH_Y, LW, BTN5_H},
    // transport rows
    {LX0, RESTART_Y, LW, BTN5_H}, {LX0 + LP, RESTART_Y, LW, BTN5_H},
    {LX0 + 2 * LP, RESTART_Y, LW, BTN5_H}, {LX0 + 3 * LP, RESTART_Y, LW, BTN5_H},
    {LX0, PLAY_Y, LW, PLAY_H}, {LX0 + LP, PLAY_Y, LW, PLAY_H},
    {LX0 + 2 * LP, PLAY_Y, LW, PLAY_H}, {LX0 + 3 * LP, PLAY_Y, LW, PLAY_H},
    // A-H group buttons: two wide rows
    {LX0, GA_Y, LW, LG_H}, {LX0 + LP, GA_Y, LW, LG_H},
    {LX0 + 2 * LP, GA_Y, LW, LG_H}, {LX0 + 3 * LP, GA_Y, LW, LG_H},
    {LX0, GE_Y, LW, LG_H}, {LX0 + LP, GE_Y, LW, LG_H},
    {LX0 + 2 * LP, GE_Y, LW, LG_H}, {LX0 + 3 * LP, GE_Y, LW, LG_H},
    // 4D encoder
    {ENC_X, ENC_Y, ENC_W, ENC_H},
    // knobs 1-8
    {SCR_X_L, KNOB_Y, KNOB_W, KNOB_H}, {SCR_X_L + 1 * KNOB_P, KNOB_Y, KNOB_W, KNOB_H},
    {SCR_X_L + 2 * KNOB_P, KNOB_Y, KNOB_W, KNOB_H}, {SCR_X_L + 3 * KNOB_P, KNOB_Y, KNOB_W, KNOB_H},
    {SCR_X_R, KNOB_Y, KNOB_W, KNOB_H}, {SCR_X_R + 1 * KNOB_P, KNOB_Y, KNOB_W, KNOB_H},
    {SCR_X_R + 2 * KNOB_P, KNOB_Y, KNOB_W, KNOB_H}, {SCR_X_R + 3 * KNOB_P, KNOB_Y, KNOB_W, KNOB_H},
    // pads (aux order: top rows first)
    {PAD_X, PAD_Y, PAD_W, PAD_H}, {PAD_X + PAD_DX, PAD_Y, PAD_W, PAD_H},
    {PAD_X + 2 * PAD_DX, PAD_Y, PAD_W, PAD_H}, {PAD_X + 3 * PAD_DX, PAD_Y, PAD_W, PAD_H},
    {PAD_X, PAD_Y + PAD_DY, PAD_W, PAD_H}, {PAD_X + PAD_DX, PAD_Y + PAD_DY, PAD_W, PAD_H},
    {PAD_X + 2 * PAD_DX, PAD_Y + PAD_DY, PAD_W, PAD_H}, {PAD_X + 3 * PAD_DX, PAD_Y + PAD_DY, PAD_W, PAD_H},
    {PAD_X, PAD_Y + 2 * PAD_DY, PAD_W, PAD_H}, {PAD_X + PAD_DX, PAD_Y + 2 * PAD_DY, PAD_W, PAD_H},
    {PAD_X + 2 * PAD_DX, PAD_Y + 2 * PAD_DY, PAD_W, PAD_H}, {PAD_X + 3 * PAD_DX, PAD_Y + 2 * PAD_DY, PAD_W, PAD_H},
    {PAD_X, PAD_Y + 3 * PAD_DY, PAD_W, PAD_H}, {PAD_X + PAD_DX, PAD_Y + 3 * PAD_DY, PAD_W, PAD_H},
    {PAD_X + 2 * PAD_DX, PAD_Y + 3 * PAD_DY, PAD_W, PAD_H}, {PAD_X + 3 * PAD_DX, PAD_Y + 3 * PAD_DY, PAD_W, PAD_H},
    // touch strip
    {LX0, TS_Y, LX1 - LX0, TS_H},
};
static_assert(sizeof(control_rects) / sizeof(control_rects[0]) == MK3_CONTROL_COUNT,
              "control_rects must match the shared control table size");

// Zip the shared identity fields with the GUI rects.
inline constexpr std::array<control, MK3_CONTROL_COUNT> build_control_table()
{
    std::array<control, MK3_CONTROL_COUNT> t{};
    for (size_t i = 0; i < t.size(); i++) {
        const auto& c = mk3_controls[i];
        t[i] = { c.name, c.label, c.bit, c.led_slot, (kind)c.kind, c.aux,
                 (int)i, control_rects[i] };
    }
    return t;
}
inline constexpr auto control_table = build_control_table();
inline constexpr size_t control_count = control_table.size();

// Buttons whose LED is fixed (not user-configurable). Delegates to the
// shared core; returns the fixed palette index, or -1.
inline int fixed_led_color(const char* name)
{
    int i = mk3_control_index(name);
    return i >= 0 ? mk3_fixed_led_color(&mk3_controls[i]) : -1;
}

// Find a control by name, or nullptr.
inline constexpr const control* find_control(const char* name)
{
    for (const auto& c : control_table)
        if (__builtin_strcmp(c.name, name) == 0)
            return &c;
    return nullptr;
}

// Alignment relations guaranteed at compile time (derived rects, not measured).
// feq: float-exact relations can drift by rounding, so compare with epsilon.
constexpr bool feq(float a, float b) { return (a > b ? a - b : b - a) < 1e-6f; }
static_assert(feq(find_control("PAD_MODE")->r.x, PAD_X), "PAD_MODE above pad col 1");
static_assert(feq(find_control("STEP")->r.x, PAD_X + 3 * PAD_DX), "STEP above pad col 4");
static_assert(feq(find_control("PAD_MODE")->r.w, PAD_W) && feq(find_control("STEP")->r.w, PAD_W),
              "buttons over pads = pad width");
static_assert(feq(find_control("LOCK")->r.y, PR_Y + 2 * PR_DY), "LOCK in the third param row");
// two center-column buttons + gap == one pad height; column spans the pad grid
static_assert(feq(find_control("PATTERN")->r.y - find_control("SCENE")->r.y, PAD_DY / 2));
static_assert(feq(find_control("SCENE")->r.h + PAD_DY / 2, PAD_H), "2 buttons + gap = pad height");
static_assert(feq(find_control("MUTE")->r.y + find_control("MUTE")->r.h, PAD_BOT),
              "center column bottom = pad grid bottom");
// left 4-col grid: all rows fill LX0..LX1
static_assert(feq(find_control("FIXED_VEL")->r.w, CC_W), "FIXED_VEL = width of buttons below");
static_assert(feq(find_control("FIXED_VEL")->r.x, CC_X), "FIXED_VEL in center column");
static_assert(feq(find_control("PITCH")->r.h, BTN5_H), "PITCH row = height of row above pads");
static_assert(feq(find_control("NOTES")->r.x + find_control("NOTES")->r.w, LX1), "NOTES right = bound");
static_assert(feq(find_control("PLAY")->r.x, LX0), "PLAY left = bound");
static_assert(feq(find_control("SHIFT")->r.x + LW, LX1), "SHIFT right = bound");
static_assert(feq(find_control("GROUP_D")->r.x + LW, LX1), "GROUP_D right = bound");
static_assert(feq(find_control("FOLLOW")->r.x + LW, LX1), "FOLLOW right = bound");
static_assert(feq(find_control("TOUCH_STRIP")->r.x, LX0) && feq(find_control("TOUCH_STRIP")->r.w, LX1 - LX0),
              "touch strip spans full grid width");
static_assert(feq(find_control("RESTART")->r.h, BTN5_H), "RESTART row = height of row above pads");
static_assert(feq(find_control("RESTART")->r.y + find_control("RESTART")->r.h,
                  find_control("SOLO")->r.y + find_control("SOLO")->r.h),
              "RESTART row bottom = SOLO bottom");
static_assert(feq(find_control("FOLLOW")->r.y, find_control("RESTART")->r.y), "transport row aligned");
static_assert(feq(find_control("PLAY")->r.y + find_control("PLAY")->r.h, PAD_BOT),
              "last row bottom = pad grid bottom");
static_assert(feq(find_control("SHIFT")->r.y + find_control("SHIFT")->r.h, PAD_BOT),
              "last row bottom = pad grid bottom");
static_assert(feq(find_control("DISPLAY_L2")->r.x - find_control("DISPLAY_L1")->r.x, DB_P) &&
              feq(find_control("DISPLAY_R2")->r.x - find_control("DISPLAY_R1")->r.x, DB_P),
              "display button pitch equal");
static_assert(feq(find_control("PLUG-IN")->r.x - find_control("CHANNEL")->r.x, LP),
              "top-left grid column pitch = LP");
static_assert(feq(find_control("KNOB_1")->r.x, SCR_X_L) && feq(find_control("KNOB_5")->r.x, SCR_X_R),
              "knobs 1/5 at the screens' left edges");
static_assert(feq(find_control("KNOB_2")->r.x - find_control("KNOB_1")->r.x, KNOB_P) &&
              feq(find_control("KNOB_8")->r.x - find_control("KNOB_7")->r.x, KNOB_P),
              "knob pitch equal across the 1x8 row");
static_assert(feq(find_control("KNOB_4")->r.x + KNOB_W, SCR_X_L + SCR_W) &&
              feq(find_control("KNOB_8")->r.x + KNOB_W, SCR_X_R + SCR_W),
              "knobs 1-4 span screen L, 5-8 span screen R");
static_assert(feq(KNOB_W * BODY_W, KNOB_H * BODY_H), "knobs square in frame pixels");

// Hit-test a normalized point against the table; returns index or -1.
inline int hit_test(float nx, float ny)
{
    for (size_t i = 0; i < control_count; i++) {
        const auto& c = control_table[i];
        if (nx >= c.r.x && nx < c.r.x + c.r.w && ny >= c.r.y && ny < c.r.y + c.r.h)
            return (int)i;
    }
    return -1;
}

} // namespace mk3
