// main_window.hpp - main window: device replica + control editor + menus.
#pragma once

#include <gtkmm.h>
#include "control_editor.hpp"
#include "device_widget.hpp"
#include "../device/hid_device.hpp"
#include "../model/config.hpp"

namespace mk3 {

class main_window : public Gtk::ApplicationWindow {
public:
    explicit main_window(config& cfg);

    device_widget& device() { return device_; }
    control_editor& editor() { return editor_; }

    // Re-render the widget's LED colors from a resolved led_state.
    void refresh_led_view(const led_state& leds);

    sigc::signal<void()>& signal_open_settings() { return signal_open_settings_; }
    sigc::signal<void()>& signal_open_screensaver() { return signal_open_screensaver_; }
    sigc::signal<void()>& signal_save() { return signal_save_; }
    sigc::signal<void()>& signal_quit() { return signal_quit_; }

protected:
    void size_allocate_vfunc(int width, int height, int baseline) override;

private:
    config& cfg_;
    device_widget device_;
    control_editor editor_;
    Gtk::Paned* paned_ = nullptr;
    bool sidebar_defaulted_ = false;
    bool applying_sidebar_size_ = false;
    int sidebar_width_ = 0;  // last user-dragged width, 0 = default (1/5 of window)
    sigc::signal<void()> signal_open_settings_;
    sigc::signal<void()> signal_open_screensaver_;
    sigc::signal<void()> signal_save_;
    sigc::signal<void()> signal_quit_;
};

} // namespace mk3
