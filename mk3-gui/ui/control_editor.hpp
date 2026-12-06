// control_editor.hpp - side panel editing the selected control's mapping.
#pragma once

#include <gtkmm.h>
#include <sigc++/sigc++.h>
#include "../model/config.hpp"

namespace mk3 {

class control_editor : public Gtk::Box {
public:
    control_editor();

    // Show the control at `index` (into mk3::controls); -1 clears.
    void show_control(int index, config& cfg);

    // Emitted when the user edits a value (so the app can apply live).
    sigc::signal<void()>& signal_changed() { return signal_changed_; }

private:
    void on_spin_changed();

    config* cfg_ = nullptr;
    int index_ = -1;
    sigc::signal<void()> signal_changed_;

    Gtk::Label title_;
    Gtk::SpinButton note_cc_;
    Gtk::SpinButton channel_;
    // MIDI routing: unchecked = shortcut-only (evdev), no MIDI emitted
    Gtk::CheckButton midi_enabled_;
    Gtk::Widget* midi_row_ = nullptr;
    Gtk::ComboBoxText led_color_;
    Gtk::ComboBoxText led_press_color_;
    Gtk::Widget* led_color_row_ = nullptr;
    Gtk::Widget* led_press_row_ = nullptr;
    // NAV_ENCODER ring LEDs, one dropdown per direction (0=up,1=left,2=right,3=down)
    Gtk::ComboBoxText nav_led_[4];
    Gtk::Widget* nav_led_row_[4] = {};
    // TOUCH_STRIP gradient end colors
    Gtk::ComboBoxText strip_led_left_;
    Gtk::ComboBoxText strip_led_right_;
    Gtk::Widget* strip_led_left_row_ = nullptr;
    Gtk::Widget* strip_led_right_row_ = nullptr;
    bool updating_ = false;
};

} // namespace mk3
