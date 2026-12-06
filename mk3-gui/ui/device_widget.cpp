// device_widget.cpp - vector rendering of the MK3 replica + hit-testing.
// All graphics are drawn with Cairo primitives from layout.hpp; no bitmaps.
#include "device_widget.hpp"
#include "../model/led_state.hpp"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace mk3 {

device_widget::device_widget()
{
    set_content_width(570);
    set_content_height(520);
    led_colors_.assign(control_count, -1);
    set_draw_func(sigc::mem_fun(*this, &device_widget::on_draw));

    click_ = Gtk::GestureClick::create();
    click_->set_button(1);
    click_->signal_pressed().connect(
        [this](int n_press, double x, double y) {
            if (n_press == 1)
                on_click(x, y);
        });
    add_controller(click_);

    motion_ = Gtk::EventControllerMotion::create();
    motion_->signal_motion().connect(sigc::mem_fun(*this, &device_widget::on_motion));
    motion_->signal_leave().connect(sigc::mem_fun(*this, &device_widget::on_leave));
    add_controller(motion_);
    add_tick_callback(sigc::mem_fun(*this, &device_widget::on_tick));
}

bool device_widget::normalize(double x, double y, float& nx, float& ny)
{
    int w = get_width(), h = get_height();
    if (w <= 0 || h <= 0)
        return false;
    float scale = std::min((float)w / BODY_W, (float)h / BODY_H);
    float ox = (w - BODY_W * scale) / 2.f;
    float oy = (h - BODY_H * scale) / 2.f;
    nx = (float)(x - ox) / (BODY_W * scale);
    ny = (float)(y - oy) / (BODY_H * scale);
    return true;
}

void device_widget::on_motion(double x, double y)
{
    float nx, ny;
    if (!normalize(x, y, nx, ny))
        return;
    int idx = hit_test(nx, ny);
    if (idx != hovered_) {
        // leaving a control: its outline fades out (unless selected)
        if (hovered_ >= 0 && hovered_ != selected_) {
            fading_ = hovered_;
            fading_alpha_ = 1.0;
        }
        hovered_ = idx;
        queue_draw();
    }
}

void device_widget::on_leave()
{
    if (hovered_ >= 0 && hovered_ != selected_) {
        fading_ = hovered_;
        fading_alpha_ = 1.0;
    }
    hovered_ = -1;
    queue_draw();
}

bool device_widget::on_tick(const Glib::RefPtr<Gdk::FrameClock>&)
{
    if (fading_ >= 0 && fading_alpha_ > 0.0) {
        fading_alpha_ -= 0.04;
        if (fading_alpha_ <= 0.0) {
            fading_alpha_ = 0.0;
            fading_ = -1;
        }
        queue_draw();
    }
    return true;
}

int device_widget::on_click(double x, double y)
{
    float nx, ny;
    if (!normalize(x, y, nx, ny))
        return -1;
    int idx = hit_test(nx, ny);
    selected_ = idx;
    queue_draw();
    signal_selected_.emit(idx);
    return idx;
}

static void rounded_rect(const Cairo::RefPtr<Cairo::Context>& cr,
                         double x, double y, double w, double h, double r)
{
    cr->begin_new_sub_path();
    cr->arc(x + w - r, y + r, r, -M_PI / 2, 0);
    cr->arc(x + w - r, y + h - r, r, 0, M_PI / 2);
    cr->arc(x + r, y + h - r, r, M_PI / 2, M_PI);
    cr->arc(x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cr->close_path();
}

void device_widget::on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h)
{
    // background
    cr->set_source_rgb(0.05, 0.05, 0.055);
    cr->paint();

    float scale = std::min((float)w / BODY_W, (float)h / BODY_H);
    float ox = (w - BODY_W * scale) / 2.f;
    float oy = (h - BODY_H * scale) / 2.f;
    cr->translate(ox, oy);
    cr->scale(scale, scale);

    // device body
    cr->set_source_rgb(0.11, 0.11, 0.12);
    rounded_rect(cr, 0, 0, BODY_W, BODY_H, 18);
    cr->fill();

    // two screens (dark glass rectangles)
    cr->set_source_rgb(0.03, 0.03, 0.035);
    rounded_rect(cr, SCR_X_L * BODY_W, SCR_Y * BODY_H, SCR_W * BODY_W, SCR_H * BODY_H, 6);
    cr->fill();
    rounded_rect(cr, SCR_X_R * BODY_W, SCR_Y * BODY_H, SCR_W * BODY_W, SCR_H * BODY_H, 6);
    cr->fill();
    cr->set_source_rgb(0.25, 0.25, 0.27);
    cr->set_font_size(11);
    cr->move_to((SCR_X_L + SCR_W / 2) * BODY_W - 24, (SCR_Y + SCR_H / 2) * BODY_H);
    cr->show_text("SCREEN L");
    cr->move_to((SCR_X_R + SCR_W / 2) * BODY_W - 24, (SCR_Y + SCR_H / 2) * BODY_H);
    cr->show_text("SCREEN R");

    // controls
    for (size_t i = 0; i < control_count; i++) {
        const auto& c = control_table[i];
        double x = c.r.x * BODY_W, y = c.r.y * BODY_H, cw = c.r.w * BODY_W, ch = c.r.h * BODY_H;
        bool sel = (int)i == selected_;
        int led = i < led_colors_.size() ? led_colors_[i] : -1;

        // LED color softened toward creme — the light shines through the
        // white/creme rubber, so lit pads look pastel, not saturated
        double fr, fg, fb;
        rgb led_rgb{0, 0, 0};
        if (led >= 0) {
            led_rgb = palette_rgb((uint8_t)led);
            fr = (led_rgb.r * 0.85 + 255.0 * 0.15) / 255.0;
            fg = (led_rgb.g * 0.85 + 248.0 * 0.15) / 255.0;
            fb = (led_rgb.b * 0.85 + 238.0 * 0.15) / 255.0;
        } else {
            fr = 0.16;
            fg = 0.16;
            fb = 0.18;
        }
        // plain buttons (not the A-H group buttons, not the 8 display buttons)
        // render black with the letters in the (softened) LED color
        bool plain = c.k == kind::button &&
                     std::strncmp(c.name, "GROUP_", 6) != 0 &&
                     std::strncmp(c.name, "DISPLAY_", 8) != 0;

        // lit pads/buttons get a radial light effect: bright center fading to
        // the softened color at the perimeter
        auto set_led_fill = [&](double cx, double cy, double r) {
            if (led < 0) {
                cr->set_source_rgb(fr, fg, fb);
                return;
            }
            auto g = Cairo::RadialGradient::create(cx, cy, r * 0.1, cx, cy, r);
            g->add_color_stop_rgb(0, (led_rgb.r * 0.475 + 255.0 * 0.525) / 255.0,
                                     (led_rgb.g * 0.475 + 255.0 * 0.525) / 255.0,
                                     (led_rgb.b * 0.475 + 255.0 * 0.525) / 255.0);
            g->add_color_stop_rgb(1, fr, fg, fb);
            cr->set_source(g);
        };

        switch (c.k) {
        case kind::pad:
            rounded_rect(cr, x, y, cw, ch, 2);
            set_led_fill(x + cw / 2, y + ch / 2, std::max(cw, ch) / 2);
            cr->fill();
            break;
        case kind::knob:
            // rotaries have no LED: flat fill, no gradient
            cr->set_source_rgb(fr, fg, fb);
            cr->arc(x + cw / 2, y + ch / 2, cw / 2, 0, 2 * M_PI);
            cr->fill();
            cr->set_source_rgb(0.35, 0.35, 0.38);
            cr->arc(x + cw / 2, y + ch / 2, cw / 4, 0, 2 * M_PI);
            cr->fill();
            break;
        case kind::encoder: {
            // the encoder body has no LED: same flat gray as the rotaries
            cr->set_source_rgb(0.16, 0.16, 0.18);
            cr->arc(x + cw / 2, y + ch / 2, cw / 2, 0, 2 * M_PI);
            cr->fill();
            cr->set_source_rgb(0.05, 0.05, 0.06);
            cr->arc(x + cw / 2, y + ch / 2, cw / 3.2, 0, 2 * M_PI);
            cr->fill();
            // ring LEDs: one small dot per direction, equal distance from
            // the encoder edge (0=up, 1=left, 2=right, 3=down)
            double cx = x + cw / 2, cy = y + ch / 2, rr = cw / 2 + 3.5;
            double dx[4] = {0, -rr, rr, 0}, dy[4] = {-rr, 0, 0, rr};
            for (int d = 0; d < 4; d++) {
                int nl = d < (int)nav_leds_.size() ? nav_leds_[d] : -1;
                if (nl >= 0) {
                    rgb col = palette_rgb((uint8_t)nl);
                    cr->set_source_rgb((col.r * 0.85 + 255.0 * 0.15) / 255.0,
                                        (col.g * 0.85 + 248.0 * 0.15) / 255.0,
                                        (col.b * 0.85 + 238.0 * 0.15) / 255.0);
                } else {
                    cr->set_source_rgb(0.16, 0.16, 0.18);
                }
                cr->arc(cx + dx[d], cy + dy[d], 2.2, 0, 2 * M_PI);
                cr->fill();
            }
            break;
        }
        case kind::strip: {
            // the strip itself is a plain dark track; the 25 LEDs are a row
            // of small dots above it, equally spaced
            cr->set_source_rgb(0.08, 0.08, 0.09);
            rounded_rect(cr, x, y, cw, ch, 2);
            cr->fill();
            double sw = cw / STRIP_LED_COUNT;
            for (int s = 0; s < STRIP_LED_COUNT; s++) {
                int sl = s < (int)strip_leds_.size() ? strip_leds_[s] : -1;
                if (sl >= 0) {
                    rgb col = palette_rgb((uint8_t)sl);
                    cr->set_source_rgb((col.r * 0.85 + 255.0 * 0.15) / 255.0,
                                        (col.g * 0.85 + 248.0 * 0.15) / 255.0,
                                        (col.b * 0.85 + 238.0 * 0.15) / 255.0);
                } else {
                    cr->set_source_rgb(0.16, 0.16, 0.18);
                }
                cr->arc(x + (s + 0.5) * sw, y - 3.5, 1.6, 0, 2 * M_PI);
                cr->fill();
            }
            break;
        }
        case kind::button:
        default:
            cr->rectangle(x, y, cw, ch);
            if (plain)
                cr->set_source_rgb(0.0, 0.0, 0.0);
            else
                set_led_fill(x + cw / 2, y + ch / 2, std::max(cw, ch) / 2);
            cr->fill();
            break;
        }

        // label: one or two lines ('\n'-separated). Knobs and the 4D encoder
        // keep centered text; all other labels are aligned left/top with a
        // margin of half the pad gap.
        if (plain)
            cr->set_source_rgb(fr, fg, fb);
        else
            cr->set_source_rgb(sel ? 1.0 : 0.75, sel ? 1.0 : 0.75, sel ? 1.0 : 0.78);
        cr->set_font_size(c.k == kind::pad ? 10.f / 1.75f : 8.f / 1.75f);
        std::vector<std::string> lines;
        std::vector<double> widths;
        double lh = 0;
        {
            std::string text(c.label);
            size_t pos = 0;
            while (true) {
                size_t nl = text.find('\n', pos);
                std::string line = nl == std::string::npos ? text.substr(pos)
                                                           : text.substr(pos, nl - pos);
                Cairo::TextExtents te;
                cr->get_text_extents(line, te);
                widths.push_back(te.width);
                lh = te.height;
                lines.push_back(line);
                if (nl == std::string::npos)
                    break;
                pos = nl + 1;
            }
        }
        bool centered = (c.k == kind::knob || c.k == kind::encoder);
        double total = lh * (double)lines.size();
        double mx = centered ? 0.0 : (PAD_DX - PAD_W) / 2 * BODY_W; // half the pad gap
        double my = centered ? 0.0 : (PAD_DY - PAD_H) / 2 * BODY_H;
        for (size_t li = 0; li < lines.size(); li++) {
            double tx = centered ? x + (cw - widths[li]) / 2 : x + mx;
            double ty = centered ? y + (ch - total) / 2 + (double)(li + 1) * lh - lh * 0.25
                                 : y + my + (double)(li + 1) * lh;
            cr->move_to(tx, ty);
            cr->show_text(lines[li]);
        }

        // selection/hover outline; corner radius matches the control's shape.
        // Solid while selected or hovered; fades out only after the pointer
        // leaves an unselected control.
        double alpha = sel ? 1.0
                           : ((int)i == hovered_ ? 1.0
                                                 : ((int)i == fading_ ? fading_alpha_ : 0.0));
        if (alpha > 0.0) {
            cr->set_source_rgba(0.3, 0.7, 1.0, alpha);
            cr->set_line_width(2);
            if (c.k == kind::knob || c.k == kind::encoder) {
                cr->arc(x + cw / 2, y + ch / 2, std::max(cw, ch) / 2 + 1, 0, 2 * M_PI);
                cr->stroke();
            } else {
                double rad = c.k == kind::button ? 0 : 2;   // buttons square, pads/strip r=2
                rounded_rect(cr, x - 1, y - 1, cw + 2, ch + 2, rad + 1);
                cr->stroke();
            }
        }
    }
}

} // namespace mk3
