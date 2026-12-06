// tray_icon.hpp - system tray icon via the StatusNotifierItem D-Bus protocol
// (org.kde.StatusNotifierItem + registration with org.kde.StatusNotifierWatcher),
// implemented over the C GDBus API - no appindicator library needed.
#pragma once

#include <sigc++/sigc++.h>

namespace mk3 {

class tray_icon {
public:
    tray_icon();
    ~tray_icon();
    tray_icon(const tray_icon&) = delete;
    tray_icon& operator=(const tray_icon&) = delete;

    // Show the tray icon with a Show/Quit menu.
    bool init();

    sigc::signal<void()>& signal_show() { return signal_show_; }
    sigc::signal<void()>& signal_quit() { return signal_quit_; }

private:
    struct priv;
    priv* p_;
    bool registered_ = false;
    sigc::signal<void()> signal_show_;
    sigc::signal<void()> signal_quit_;
};

} // namespace mk3
