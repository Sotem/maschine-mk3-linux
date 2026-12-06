// device_widget.hpp - custom GtkWidget rendering the MK3 front panel as
// vector graphics (Cairo) from the layout table, with click-to-select.
#pragma once

#include <array>
#include <gtkmm.h>
#include <sigc++/sigc++.h>
#include "../model/layout.hpp"

namespace mk3 {

class device_widget : public Gtk::DrawingArea {
public:
    device_widget();

    // Emitted when a control is clicked; index into mk3::controls, -1 = none.
    sigc::signal<void(int)>& signal_selected() { return signal_selected_; }

    void set_selected(int index) { selected_ = index; queue_draw(); }
    int selected() const { return selected_; }

    // LED colors currently shown per control (for rendering lit state),
    // keyed by control index; -1 = off.
    void set_led_colors(const std::vector<int>& colors) { led_colors_ = colors; queue_draw(); }
    // 25 touch-strip dot colors (palette idx or -1), left to right.
    void set_strip_led_colors(const std::vector<int>& colors) { strip_leds_ = colors; queue_draw(); }
    // NAV_ENCODER ring dot colors: 0=up, 1=left, 2=right, 3=down.
    void set_nav_led_colors(const std::array<int, 4>& colors) { nav_leds_ = colors; queue_draw(); }

private:
    void on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int w, int h);
    int on_click(double x, double y);
    void on_motion(double x, double y);
    void on_leave();
    bool on_tick(const Glib::RefPtr<Gdk::FrameClock>& clock);
    bool normalize(double x, double y, float& nx, float& ny);

    sigc::signal<void(int)> signal_selected_;
    int selected_ = -1;
    int hovered_ = -1;           // solid outline while hovered
    int fading_ = -1;            // outline fading out after the pointer left it
    double fading_alpha_ = 0.0;  // never fades on the selected control
    std::vector<int> led_colors_;   // parallel to controls, palette idx or -1
    std::vector<int> strip_leds_;   // 25 strip dots, palette idx or -1
    std::array<int, 4> nav_leds_{-1, -1, -1, -1};
    Glib::RefPtr<Gtk::GestureClick> click_;
    Glib::RefPtr<Gtk::EventControllerMotion> motion_;
};

} // namespace mk3
