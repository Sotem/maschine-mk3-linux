// curve_editor.cpp - see curve_editor.hpp.
#include "curve_editor.hpp"

#include <algorithm>
#include <cmath>

namespace mk3 {

curve_editor::curve_editor()
{
    set_content_width(240);
    set_content_height(180);
    set_draw_func(sigc::mem_fun(*this, &curve_editor::on_draw));

    // One GestureClick owns the button-1 sequence (a GestureDrag would claim
    // it on press and deny the click gesture, so double-clicks never fired);
    // dragging is done manually via EventControllerMotion while the button is
    // held.
    click_gesture_ = Gtk::GestureClick::create();
    click_gesture_->set_button(1);
    click_gesture_->signal_pressed().connect(
        sigc::mem_fun(*this, &curve_editor::on_pressed));
    click_gesture_->signal_released().connect(
        sigc::mem_fun(*this, &curve_editor::on_released));
    add_controller(click_gesture_);

    motion_gesture_ = Gtk::EventControllerMotion::create();
    motion_gesture_->signal_motion().connect(
        sigc::mem_fun(*this, &curve_editor::on_motion));
    add_controller(motion_gesture_);
}

void curve_editor::set_curve(double p1x, double p1y, double p2x, double p2y)
{
    p1x_ = std::clamp(p1x, 0.0, 1.0);
    p1y_ = std::clamp(p1y, 0.0, 1.0);
    p2x_ = std::clamp(p2x, 0.0, 1.0);
    p2y_ = std::clamp(p2y, 0.0, 1.0);
    queue_draw();
}

double curve_editor::to_px(double wx) const
{
    return std::clamp((wx - margin) / plot_w(), 0.0, 1.0);
}

double curve_editor::to_py(double wy) const
{
    return std::clamp((get_height() - margin - wy) / plot_h(), 0.0, 1.0);
}

// cubic bezier with fixed endpoints (0,0)-(1,1), 1D component
static double bez(double t, double p1, double p2)
{
    double u = 1.0 - t;
    return 3.0 * u * u * t * p1 + 3.0 * u * t * t * p2 + t * t * t;
}

void curve_editor::on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h)
{
    // frame
    cr->set_source_rgb(0.15, 0.15, 0.17);
    cr->rectangle(0, 0, w, h);
    cr->fill();
    cr->set_source_rgb(0.25, 0.25, 0.28);
    cr->rectangle(margin, margin, plot_w(), plot_h());
    cr->fill();

    // linear reference diagonal
    cr->set_source_rgba(0.5, 0.5, 0.55, 0.7);
    cr->set_dash(std::vector<double>{4.0, 4.0}, 0.0);
    cr->move_to(to_wx(0), to_wy(0));
    cr->line_to(to_wx(1), to_wy(1));
    cr->stroke();
    cr->unset_dash();

    // control polygon
    cr->set_source_rgba(0.6, 0.6, 0.65, 0.6);
    cr->move_to(to_wx(0), to_wy(0));
    cr->line_to(to_wx(p1x_), to_wy(p1y_));
    cr->line_to(to_wx(p2x_), to_wy(p2y_));
    cr->line_to(to_wx(1), to_wy(1));
    cr->stroke();

    // the curve itself
    cr->set_source_rgb(0.35, 0.65, 1.0);
    cr->set_line_width(2.0);
    for (int i = 0; i <= 64; i++) {
        double t = i / 64.0;
        double x = bez(t, p1x_, p2x_);
        double y = bez(t, p1y_, p2y_);
        if (i == 0)
            cr->move_to(to_wx(x), to_wy(y));
        else
            cr->line_to(to_wx(x), to_wy(y));
    }
    cr->stroke();

    // handles
    for (int i = 0; i < 2; i++) {
        double x = i == 0 ? p1x_ : p2x_;
        double y = i == 0 ? p1y_ : p2y_;
        cr->set_source_rgb(1.0, 1.0, 1.0);
        cr->arc(to_wx(x), to_wy(y), 6.0, 0.0, 2.0 * M_PI);
        cr->fill();
        cr->set_source_rgb(0.35, 0.65, 1.0);
        cr->arc(to_wx(x), to_wy(y), 3.5, 0.0, 2.0 * M_PI);
        cr->fill();
    }

    // axis labels: soft left/bottom, loud right/top
    cr->set_source_rgb(0.7, 0.7, 0.72);
    cr->set_font_size(10.0);
    cr->move_to(margin, h - 4.0);
    cr->show_text("soft");
    cr->move_to(w - margin - 34.0, h - 4.0);
    cr->show_text("hard");
    cr->move_to(4.0, to_wy(1.0) + 4.0);
    cr->show_text("loud");
    cr->move_to(4.0, to_wy(0.0) + 4.0);
    cr->show_text("quiet");
}

void curve_editor::on_pressed(int, double wx, double wy)
{
    double d1 = std::hypot(wx - to_wx(p1x_), wy - to_wy(p1y_));
    double d2 = std::hypot(wx - to_wx(p2x_), wy - to_wy(p2y_));
    int target = 0;
    if (d1 <= d2 && d1 < 16.0)
        target = 1;
    else if (d2 < 16.0)
        target = 2;

    // ctrl+click on a handle resets it to its exact linear default position
    auto mods = click_gesture_->get_current_event_state();
    if ((mods & Gdk::ModifierType::CONTROL_MASK) == Gdk::ModifierType::CONTROL_MASK
        && target) {
        if (target == 1) {
            p1x_ = lin_p1_;
            p1y_ = lin_p1_;
        } else {
            p2x_ = lin_p2_;
            p2y_ = lin_p2_;
        }
        queue_draw();
        signal_changed_.emit();
        return;
    }

    button_down_ = true;
    drag_ = target;
}

void curve_editor::on_released(int, double, double)
{
    button_down_ = false;
    drag_ = 0;
}

void curve_editor::on_motion(double wx, double wy)
{
    if (!button_down_ || !drag_)
        return;
    double x = to_px(wx);
    double y = to_py(wy);
    if (drag_ == 1) {
        p1x_ = x;
        p1y_ = y;
    } else {
        p2x_ = x;
        p2y_ = y;
    }
    queue_draw();
    signal_changed_.emit();
}

} // namespace mk3
