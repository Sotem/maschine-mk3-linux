// screensaver_settings.hpp - pattern multi-select + preview dialog.
#pragma once

#include <gtkmm.h>
#include <sigc++/sigc++.h>
#include "../model/config.hpp"
#include "../screensaver/patterns.hpp"

namespace mk3 {

class screensaver_settings_dialog : public Gtk::Dialog {
public:
    screensaver_settings_dialog(Gtk::Window& parent, config& cfg);

    // Emitted when the Preview button is clicked, and when the dialog is
    // hidden (so the caller can stop the preview).
    sigc::signal<void()>& signal_preview_start() { return signal_preview_start_; }
    sigc::signal<void()>& signal_preview_stop() { return signal_preview_stop_; }
    sigc::signal<void()>& signal_changed() { return signal_changed_; }

private:
    config& cfg_;
    sigc::signal<void()> signal_preview_start_;
    sigc::signal<void()> signal_preview_stop_;
    sigc::signal<void()> signal_changed_;
    Gtk::CheckButton ripple_{"Ripple"}, wave_{"Wave"},
        sparkle_{"Star sparkle"}, snake_{"Snake"};
    Gtk::SpinButton fps_;
};

} // namespace mk3
