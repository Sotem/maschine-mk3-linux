// curve_editor.hpp - draggable cubic-bezier editor for the velocity curve.
// Endpoints are fixed at (0,0) and (1,1); the two control points can be
// dragged inside the square. Up (larger y) = louder output for a given
// input: above the diagonal = soft hits louder (log-like), below = only
// hard hits loud (exp-like).
#pragma once

#include <gtkmm.h>
#include <sigc++/sigc++.h>

namespace mk3 {

class curve_editor : public Gtk::DrawingArea {
public:
    curve_editor();

    void set_curve(double p1x, double p1y, double p2x, double p2y);
    double p1x() const { return p1x_; }
    double p1y() const { return p1y_; }
    double p2x() const { return p2x_; }
    double p2y() const { return p2y_; }

    sigc::signal<void()>& signal_changed() { return signal_changed_; }

private:
    static constexpr double margin = 16.0;

    // linear default handle positions (matches MK3_CURVE_LINEAR)
    static constexpr double lin_p1_ = 1.0 / 3.0;
    static constexpr double lin_p2_ = 2.0 / 3.0;

    double p1x_ = lin_p1_, p1y_ = lin_p1_;
    double p2x_ = lin_p2_, p2y_ = lin_p2_;
    bool button_down_ = false;
    int drag_ = 0;                 // 0 = none, 1 = p1, 2 = p2
    sigc::signal<void()> signal_changed_;
    Glib::RefPtr<Gtk::GestureClick> click_gesture_;
    Glib::RefPtr<Gtk::EventControllerMotion> motion_gesture_;

    double plot_w() const { return get_width() - 2 * margin; }
    double plot_h() const { return get_height() - 2 * margin; }
    // plot coords (0..1, y up) <-> widget coords (y down)
    double to_wx(double x) const { return margin + x * plot_w(); }
    double to_wy(double y) const { return get_height() - margin - y * plot_h(); }
    double to_px(double wx) const;
    double to_py(double wy) const;

    void on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h);
    void on_pressed(int n_press, double wx, double wy);
    void on_released(int n_press, double wx, double wy);
    void on_motion(double wx, double wy);
};

} // namespace mk3
