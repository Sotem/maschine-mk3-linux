// global_settings.hpp - popup dialog: global channel, velocity curve,
// screensaver inactivity, Save button (writes config.json only on Save).
#pragma once

#include <gtkmm.h>
#include <sigc++/sigc++.h>
#include "../model/config.hpp"
#include "curve_editor.hpp"

namespace mk3 {

class global_settings_dialog : public Gtk::Dialog {
public:
    global_settings_dialog(Gtk::Window& parent, config& cfg);

    // Emitted when Save is pressed (config already updated in memory).
    sigc::signal<void()>& signal_saved() { return signal_saved_; }

private:
    config& cfg_;
    sigc::signal<void()> signal_saved_;
    Gtk::SpinButton channel_;
    curve_editor curve_;
    Gtk::SpinButton idle_;
    Gtk::Button* save_btn_;
};

} // namespace mk3
