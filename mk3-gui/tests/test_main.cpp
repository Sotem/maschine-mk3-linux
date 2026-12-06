// test_main.cpp - unit tests for the non-UI logic of mk3-gui.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <set>
#include <string>
#include <unistd.h>

#include "../device/mk3.hpp"
#include "../driver/driver_iface.hpp"
#include "../midi/curve.hpp"
#include "../midi/mapper.hpp"
#include "../model/config.hpp"
#include "../model/layout.hpp"
#include "../model/led_state.hpp"
#include "../screensaver/patterns.hpp"
#include "mk3-core/default_map.h"
#include "mk3-core/mk3_cfg.h"

using namespace mk3;

static int failures = 0;
#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        failures++; \
    } \
} while (0)

static void test_layout()
{
    // unique bits (where set), unique led slots (where set)
    std::set<int> bits, slots;
    std::set<int> pad_aux;
    for (const auto& c : control_table) {
        if (c.bit >= 0) {
            CHECK(bits.insert(c.bit).second);
            CHECK(c.bit < 80);
        }
        if (c.led_slot >= 0) {
            CHECK(slots.insert(c.led_slot).second);
            CHECK(c.led_slot < 62);
        }
        if (c.k == kind::pad)
            pad_aux.insert(c.aux);
        // rects inside the body
        CHECK(c.r.x >= 0.f && c.r.y >= 0.f);
        CHECK(c.r.x + c.r.w <= 1.01f && c.r.y + c.r.h <= 1.01f);
    }
    CHECK(pad_aux.size() == 16);   // all pad indices 0-15 present
    CHECK(control_count == 84);
    // hit-test finds a pad at its center
    int idx = hit_test(control_table[67].r.x + control_table[67].r.w / 2,
                       control_table[67].r.y + control_table[67].r.h / 2);
    CHECK(idx == 67);
    CHECK(find_control("PLAY")->bit == 45);
    CHECK(find_control("PLAY")->led_slot == 41);
    // pad labels follow device numbering: PAD_1 = bottom-left = aux 12
    const control* p1 = find_control("PAD_1");
    CHECK(p1 && p1->aux == 12);
    CHECK(p1->r.y > 0.8f);   // bottom row
    const control* p13 = find_control("PAD_13");
    CHECK(p13 && p13->aux == 0 && p13->r.y < 0.6f);  // top row
}

static void test_curve()
{
    // linear bezier must match mk3d's exact linear mapping
    mk3_curve lin = MK3_CURVE_LINEAR;
    for (int v = 0; v <= 31; v++) {
        int expect = v ? (v * 127 + 15) / 31 : 0;
        CHECK(apply_curve(v, 31, lin) == expect);
    }
    // pressure: mk3d truncates (p*127/15); round-half-up differs by at most 1
    for (int p = 0; p <= 15; p++) {
        int trunc = p * 127 / 15;
        int rhu = (p * 127 + 7) / 15;
        int got = apply_curve(p, 15, lin);
        CHECK(got == trunc || got == rhu);
    }
    // log-shaped curve (above the diagonal): soft hit louder than linear
    mk3_curve logc = { 0.2, 0.7, 0.4, 0.9 };
    CHECK(apply_curve(4, 31, logc) > apply_curve(4, 31, lin));
    // exp-shaped curve (below the diagonal): soft hit quieter than linear
    mk3_curve expc = { 0.6, 0.1, 0.8, 0.3 };
    CHECK(apply_curve(4, 31, expc) < apply_curve(4, 31, lin));
    // bounds
    CHECK(apply_curve(0, 31, lin) == 0);
    CHECK(apply_curve(31, 31, lin) == 127);
}

static void test_mapper_defaults()
{
    config cfg;   // defaults
    mapper mp(cfg);
    // bottom-left pad (index 12) = note 36
    msg m = mp.pad_strike(12, 31);
    CHECK(m.type == msg_type::noteon);
    CHECK(m.a == 36);
    CHECK(m.b == 127);
    CHECK(m.channel == 0);
    // top-left pad (index 0) = note 48
    CHECK(mp.pad_strike(0, 31).a == 48);
    // PLAY button (bit 45): default CC 20 + rank of bit 45
    msg b = mp.button(45, true);
    CHECK(b.type == msg_type::cc);
    CHECK(b.b == 127);
    CHECK(b.a >= 20);
    msg b0 = mp.button(45, false);
    CHECK(b0.b == 0);
    // knob 1 -> CC 71, full value -> 127
    msg k = mp.knob(0, 999);
    CHECK(k.a == 71);
    CHECK(k.b == 127);
    // strip full -> 127
    CHECK(mp.strip(1024).b == 127);
    CHECK(mp.strip(1024).a == 1);
    // per-control override
    cfg.ctrl("PLAY").note_or_cc = 55;
    cfg.ctrl("PLAY").channel = 9;
    mapper mp2(cfg);
    msg o = mp2.button(45, true);
    CHECK(o.a == 55);
    CHECK(o.channel == 9);
}

static void test_driver_iface()
{
    // fake sysfs attribute tree backing the driver interface
    char tmpl[] = "/tmp/mk3-iface-XXXXXX";
    char* dir = mkdtemp(tmpl);
    CHECK(dir != nullptr);
    if (!dir)
        return;
    std::string base = dir;
    driver_iface dev(base);

    // unavailable until the driver exposes led_state
    CHECK(!dev.available());
    CHECK(dev.idle_ms() == -1);   // missing idle_ms reads as -1

    // led_state: known 103-byte payload (62 r80 + 41 r81)
    std::string leds_path = base + "/led_state";
    {
        uint8_t buf[62 + 41];
        for (int i = 0; i < (int)sizeof buf; i++)
            buf[i] = (uint8_t)(i + 1);
        FILE* f = fopen(leds_path.c_str(), "wb");
        fwrite(buf, 1, sizeof buf, f);
        fclose(f);
    }
    CHECK(dev.available());
    led_state leds;
    CHECK(dev.read_led_state(leds));
    CHECK(leds.r80[0] == 1 && leds.r80[61] == 62);
    CHECK(leds.r81[0] == 63 && leds.r81[40] == 103);
    // truncated state is rejected, availability unchanged
    {
        FILE* f = fopen(leds_path.c_str(), "wb");
        fputs("short", f);
        fclose(f);
    }
    CHECK(dev.available());
    CHECK(!dev.read_led_state(leds));

    // idle_ms
    {
        FILE* f = fopen((base + "/idle_ms").c_str(), "w");
        fputs("4242", f);
        fclose(f);
    }
    CHECK(dev.idle_ms() == 4242);

    // config push: blob lands on disk with magic/version and routing flags
    config cfg;
    cfg.global_channel = 5;
    cfg.ctrl("PLAY").midi_enabled = false;   // shortcut-only control
    cfg.ctrl("PLAY").channel = 9;            // per-control channel override
    CHECK(dev.push_config(cfg));
    struct mk3_cfg_blob blob;
    {
        FILE* f = fopen((base + "/config").c_str(), "rb");
        CHECK(f != nullptr);
        if (!f)
            return;
        CHECK(fread(&blob, 1, sizeof blob, f) == sizeof blob);
        fclose(f);
    }
    CHECK(blob.magic == MK3_CFG_MAGIC);
    CHECK(blob.version == MK3_CFG_VERSION);
    CHECK(blob.globals.global_channel == 5);
    int play = mk3_control_index("PLAY");
    CHECK(play >= 0);
    CHECK((blob.controls[play].flags & MK3_ROUTE_MIDI) == 0);
    int grp = mk3_control_index("GROUP_A");
    CHECK(grp >= 0);
    CHECK((blob.controls[grp].flags & MK3_ROUTE_MIDI) != 0);

    // blob validation: a good push is accepted, corrupt magic, version,
    // globals_len or a truncated size are rejected
    CHECK(mk3_cfg_blob_valid(&blob, sizeof blob));
    CHECK(!mk3_cfg_blob_valid(&blob, sizeof blob - 1));
    CHECK(!mk3_cfg_blob_valid(&blob, 0));
    struct mk3_cfg_blob bad = blob;
    bad.magic = 0xDEADBEEF;
    CHECK(!mk3_cfg_blob_valid(&bad, sizeof bad));
    bad = blob;
    bad.version = MK3_CFG_VERSION + 1;
    CHECK(!mk3_cfg_blob_valid(&bad, sizeof bad));
    bad = blob;
    bad.globals_len = 0;
    CHECK(!mk3_cfg_blob_valid(&bad, sizeof bad));

    // round-trip through the blob layout: effective accessors see the
    // pushed per-control overrides and fall back to globals/defaults
    CHECK(mk3_cfg_channel(&blob, play) == 9);
    CHECK(mk3_cfg_channel(&blob, grp) == 5);   // -1 -> global channel
    CHECK(mk3_cfg_note_or_cc(&blob, play) ==
          mk3_default_note_or_cc(&mk3_controls[play]));

    // screensaver override + frame write
    CHECK(dev.set_override(true));
    {
        FILE* f = fopen((base + "/override").c_str(), "rb");
        CHECK(f != nullptr);
        char o = 0;
        CHECK(fread(&o, 1, 1, f) == 1 && o == '1');
        fclose(f);
    }
    led_state frame;
    frame.r80[LED_PLAY] = COLOR_GREEN;
    frame.r81[5] = COLOR_RED;
    CHECK(dev.write_frame(frame));
    {
        uint8_t buf[62 + 41] = {0};
        FILE* f = fopen((base + "/frame").c_str(), "rb");
        CHECK(f != nullptr);
        if (!f)
            return;
        CHECK(fread(buf, 1, sizeof buf, f) == sizeof buf);
        fclose(f);
        CHECK(buf[LED_PLAY] == COLOR_GREEN);
        CHECK(buf[62 + 5] == COLOR_RED);
    }

    // cleanup
    for (const char* attr : {"led_state", "idle_ms", "config", "override", "frame"})
        unlink((base + "/" + attr).c_str());
    rmdir(base.c_str());
}

static void test_leds()
{
    config cfg;
    cfg.base_led_color = COLOR_BLUE;
    led_state s = resolve_leds(cfg);
    // PLAY is fixed green; VOLUME is fixed white; group buttons follow the
    // base color but in its dim variant
    CHECK(s.r80[LED_PLAY] == COLOR_GREEN);
    CHECK(s.r80[LED_VOLUME] == COLOR_WHITE);
    CHECK(s.r80[LED_COLOR_A] == COLOR_DIMBLUE);
    // strip gradient 100% -> all 25 lit
    for (int i = 0; i < STRIP_LED_COUNT; i++)
        CHECK(s.r81[i] == COLOR_BLUE);
    // gradient 50% -> first 12 lit, rest off
    cfg.strip_gradient = 50;
    s = resolve_leds(cfg);
    CHECK(s.r81[0] == COLOR_BLUE);
    CHECK(s.r81[11] == COLOR_BLUE);
    CHECK(s.r81[12] == COLOR_OFF);
    CHECK(s.r81[24] == COLOR_OFF);
    // per-control override + press override: group buttons always use the
    // dim variant, even while pressed
    cfg.ctrl("GROUP_A").led_color = COLOR_RED;
    cfg.ctrl("GROUP_A").led_press_color = COLOR_WHITE;
    s = resolve_leds(cfg, {"GROUP_A"});
    CHECK(s.r80[LED_COLOR_A] == COLOR_WHITE);   // white has no dim variant
    cfg.ctrl("GROUP_A").led_press_color = COLOR_GREEN;
    s = resolve_leds(cfg, {"GROUP_A"});
    CHECK(s.r80[LED_COLOR_A] == COLOR_DIMGREEN); // pressed group stays dim
    s = resolve_leds(cfg);
    CHECK(s.r80[LED_COLOR_A] == COLOR_DIMRED);
    // fixed-LED buttons ignore overrides: PLAY always green, RECORD always
    // red, other fixed buttons (e.g. CHANNEL) always white
    cfg.ctrl("PLAY").led_color = COLOR_RED;
    cfg.ctrl("PLAY").led_press_color = COLOR_WHITE;
    cfg.ctrl("CHANNEL").led_color = COLOR_BLUE;
    s = resolve_leds(cfg, {"PLAY", "CHANNEL"});
    CHECK(s.r80[LED_PLAY] == COLOR_GREEN);
    CHECK(s.r80[LED_CHANNEL] == COLOR_WHITE);
    CHECK(fixed_led_color("RECORD") == COLOR_RED);
    CHECK(fixed_led_color("GROUP_A") == -1);
    CHECK(fixed_led_color("VOLUME") == COLOR_WHITE);
    // pad LED slot order matches input pad index: aux 12 (bottom-left, PAD_1)
    // -> slot 12; slot 0 is the top-left pad (hardware-verified).
    // Pads use the dim variant normally and the non-dim variant while held.
    cfg.ctrl("PAD_1").led_color = COLOR_GREEN;
    s = resolve_leds(cfg);
    CHECK(s.r81[PAD_LED_BASE + 12] == COLOR_DIMGREEN);
    CHECK(s.r81[PAD_LED_BASE + 0] == COLOR_DIMBLUE);
    s = resolve_leds(cfg, {"PAD_1"});
    CHECK(s.r81[PAD_LED_BASE + 12] == COLOR_GREEN);   // held pad: non-dim
    // dim/bright variant helpers are idempotent and leave other colors alone
    CHECK(dim_palette_variant(COLOR_DIMBLUE) == COLOR_DIMBLUE);
    CHECK(dim_palette_variant(COLOR_WHITE) == COLOR_WHITE);
    CHECK(bright_palette_variant(COLOR_DIMBLUE) == COLOR_BLUE);
    CHECK(bright_palette_variant(COLOR_BLUE) == COLOR_BLUE);
    CHECK(bright_palette_variant(COLOR_WHITE) == COLOR_WHITE);
    // display mode (dim_color_leds=false) renders full-brightness colors for
    // the on-screen interface: group buttons and pads are not dimmed
    s = resolve_leds(cfg, {}, false);
    CHECK(s.r80[LED_COLOR_A] == COLOR_RED);      // GROUP_A led_color, not dimmed
    s = resolve_leds(cfg);
    CHECK(s.r80[LED_COLOR_A] == COLOR_DIMRED);   // hardware dims it
    config cfg2;
    s = resolve_leds(cfg2, {}, false);
    CHECK(s.r80[LED_COLOR_A] == COLOR_BLUE);
    CHECK(s.r81[PAD_LED_BASE + 12] == COLOR_BLUE);
    s = resolve_leds(cfg2, {"PAD_1"}, false);
    CHECK(s.r81[PAD_LED_BASE + 12] == COLOR_BLUE);
    // hue wheel nearest match
    CHECK(nearest_palette_hue(0.f) == COLOR_RED);
    CHECK(nearest_palette_hue(240.f) == COLOR_BLUE);
    CHECK(nearest_palette_hue(120.f) == COLOR_GREEN || nearest_palette_hue(120.f) == COLOR_LIME);
    // touch strip: while touched only the 3 LEDs closest to the finger are
    // lit, at max brightness (non-dim variant); the rest stay off
    {
        config sc;
        sc.strip_led_left = COLOR_DIMBLUE;
        sc.strip_led_right = COLOR_DIMBLUE;
        // untouched: full gradient at the configured (dim) color
        led_state idle = resolve_leds(sc);
        CHECK(idle.r81[0] == COLOR_DIMBLUE);
        CHECK(idle.r81[24] == COLOR_DIMBLUE);
        // finger at center (pos 512 -> LED 12): LEDs 11-13 max brightness
        led_state touch = resolve_leds(sc, {}, true, 512);
        CHECK(touch.r81[11] == COLOR_BLUE);
        CHECK(touch.r81[12] == COLOR_BLUE);
        CHECK(touch.r81[13] == COLOR_BLUE);
        CHECK(touch.r81[10] == COLOR_OFF);
        CHECK(touch.r81[14] == COLOR_OFF);
        CHECK(touch.r81[0] == COLOR_OFF);
        CHECK(touch.r81[24] == COLOR_OFF);
        // finger near the left edge (pos 20 -> LED 0): LEDs 0-1 lit
        led_state edge = resolve_leds(sc, {}, true, 20);
        CHECK(edge.r81[0] == COLOR_BLUE);
        CHECK(edge.r81[1] == COLOR_BLUE);
        CHECK(edge.r81[2] == COLOR_OFF);
        // finger at the far right (pos 1024 -> LED 24): LEDs 23-24 lit
        led_state far = resolve_leds(sc, {}, true, 1024);
        CHECK(far.r81[22] == COLOR_OFF);
        CHECK(far.r81[23] == COLOR_BLUE);
        CHECK(far.r81[24] == COLOR_BLUE);
    }
}

static void test_patterns()
{
    for (pattern p : {pattern::ripple, pattern::wave, pattern::sparkle, pattern::snake}) {
        led_state s;
        render_pattern(p, 1.234, s);
        // at least some LEDs lit
        int lit = 0;
        for (auto v : s.r80) if (v != 0) lit++;
        for (auto v : s.r81) if (v != 0) lit++;
        CHECK(lit > 5);
        // all 4 nav ring LEDs (slots 58-61) are driven; sparkle is random
        // per time bucket, so sample several times and require each lit once
        bool nav_lit[4] = {false, false, false, false};
        for (double t : {0.5, 1.234, 2.7, 4.2, 5.9}) {
            render_pattern(p, t, s);
            for (int d = 0; d < 4; d++)
                if (s.r80[LED_ENC_TOP + d] != COLOR_OFF)
                    nav_lit[d] = true;
        }
        for (int d = 0; d < 4; d++)
            CHECK(nav_lit[d]);
    }
    pattern p;
    CHECK(parse_pattern("ripple", p) && p == pattern::ripple);
    CHECK(!parse_pattern("nope", p));
}

static void test_config_io()
{
    config cfg;
    cfg.global_channel = 5;
    cfg.curve_p1x = 0.2;
    cfg.curve_p1y = 0.7;
    cfg.curve_p2x = 0.4;
    cfg.curve_p2y = 0.9;
    cfg.base_led_color = COLOR_ORANGE;
    cfg.strip_gradient = 40;
    cfg.strip_led_left = COLOR_RED;
    cfg.strip_led_right = COLOR_GREEN;
    cfg.idle_minutes = 17;
    cfg.screensaver_fps = 30;
    cfg.patterns = {"wave", "snake"};
    cfg.ctrl("PLAY").note_or_cc = 33;
    cfg.ctrl("PLAY").channel = 9;
    cfg.ctrl("PLAY").led_color = COLOR_PINK;
    cfg.ctrl("PLAY").led_press_color = COLOR_WHITE;
    cfg.ctrl("PLAY").midi_enabled = false;   // shortcut-only, no MIDI
    cfg.ctrl("NAV_ENCODER").led_dir[0] = COLOR_RED;
    cfg.ctrl("NAV_ENCODER").led_dir[3] = COLOR_BLUE;
    std::string path = "/tmp/mk3-gui-test-config.json";
    CHECK(cfg.save(path));
    config loaded;
    CHECK(loaded.load(path));
    CHECK(loaded.global_channel == 5);
    CHECK(loaded.curve_p1x == 0.2);
    CHECK(loaded.curve_p1y == 0.7);
    CHECK(loaded.curve_p2x == 0.4);
    CHECK(loaded.curve_p2y == 0.9);
    CHECK(loaded.base_led_color == COLOR_ORANGE);
    CHECK(loaded.strip_gradient == 40);
    CHECK(loaded.strip_led_left == COLOR_RED);
    CHECK(loaded.strip_led_right == COLOR_GREEN);
    CHECK(loaded.idle_minutes == 17);
    CHECK(loaded.screensaver_fps == 30);
    CHECK(loaded.patterns == (std::vector<std::string>{"wave", "snake"}));
    const control_cfg& cc = loaded.ctrl("PLAY");
    CHECK(cc.note_or_cc == 33 && cc.channel == 9);
    CHECK(cc.led_color == COLOR_PINK && cc.led_press_color == COLOR_WHITE);
    CHECK(!cc.midi_enabled);
    // controls never touched stay unset and default to MIDI-enabled
    CHECK(const_cast<const config*>(&loaded)->ctrl("GROUP_A") == nullptr);
    const control_cfg& nav = loaded.ctrl("NAV_ENCODER");
    CHECK(nav.led_dir[0] == COLOR_RED && nav.led_dir[3] == COLOR_BLUE);
    CHECK(nav.led_dir[1] == -1 && nav.led_dir[2] == -1);
    // fps is clamped to 1-60 on load
    {
        FILE* f = fopen("/tmp/mk3-gui-test-fps.json", "w");
        fputs("{\"screensaver_fps\": 999}", f);
        fclose(f);
        config c3;
        CHECK(c3.load("/tmp/mk3-gui-test-fps.json"));
        CHECK(c3.screensaver_fps == 60);
    }
    {
        FILE* f = fopen("/tmp/mk3-gui-test-fps.json", "w");
        fputs("{\"screensaver_fps\": -5}", f);
        fclose(f);
        config c4;
        CHECK(c4.load("/tmp/mk3-gui-test-fps.json"));
        CHECK(c4.screensaver_fps == 1);
    }
    // missing file -> load false, defaults kept
    config c2;
    CHECK(!c2.load("/tmp/does-not-exist-mk3.json"));
    CHECK(c2.global_channel == 0);
    CHECK(c2.screensaver_fps == 25);
}

int main()
{
    test_layout();
    test_curve();
    test_mapper_defaults();
    test_driver_iface();
    test_leds();
    test_patterns();
    test_config_io();
    if (failures) {
        printf("%d FAILURES\n", failures);
        return 1;
    }
    printf("all tests passed\n");
    return 0;
}
