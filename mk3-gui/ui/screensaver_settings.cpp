// screensaver_settings.cpp - pattern picker with live preview on the device.
#include "screensaver_settings.hpp"

namespace mk3 {

screensaver_settings_dialog::screensaver_settings_dialog(Gtk::Window& parent, config& cfg)
    : Gtk::Dialog("Screensaver patterns", parent, true), cfg_(cfg)
{
    set_default_size(300, -1);
    auto* box = get_content_area();
    box->set_margin(12);
    box->set_spacing(8);

    auto enabled = [this](pattern p) {
        const char* n = pattern_name(p);
        for (const auto& s : cfg_.patterns)
            if (s == n) return true;
        return false;
    };

    auto hook = [&](Gtk::CheckButton& cb, pattern p) {
        cb.set_active(enabled(p));
        cb.signal_toggled().connect([this, p, &cb, enabled] {
            const char* n = pattern_name(p);
            if (cb.get_active()) {
                if (!enabled(p))
                    cfg_.patterns.push_back(n);
            } else {
                auto& v = cfg_.patterns;
                for (auto it = v.begin(); it != v.end(); ++it)
                    if (*it == n) { v.erase(it); break; }
            }
            signal_changed_.emit();
        });
        box->append(cb);
    };

    hook(ripple_, pattern::ripple);
    hook(wave_, pattern::wave);
    hook(sparkle_, pattern::sparkle);
    hook(snake_, pattern::snake);

    auto* fps_row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    auto* fps_label = Gtk::make_managed<Gtk::Label>("Animation FPS");
    fps_label->set_xalign(0);
    fps_row->append(*fps_label);
    fps_.set_range(1, 60);
    fps_.set_increments(1, 5);
    fps_.set_value(cfg_.screensaver_fps);
    fps_.set_tooltip_text("Screensaver animation frame rate (1-60 FPS)");
    fps_.signal_value_changed().connect([this] {
        int v = (int)fps_.get_value();
        if (v < 1) v = 1;
        else if (v > 60) v = 60;
        cfg_.screensaver_fps = v;
        signal_changed_.emit();
    });
    fps_row->append(fps_);
    box->append(*fps_row);

    auto* preview_btn = Gtk::make_managed<Gtk::Button>("Preview");
    preview_btn->signal_clicked().connect([this] { signal_preview_start_.emit(); });
    box->append(*preview_btn);

    auto* hint = Gtk::make_managed<Gtk::Label>(
        "Preview runs the selected patterns on the device LEDs; "
        "closing this window stops the preview.");
    hint->set_xalign(0);
    hint->set_wrap(true);
    box->append(*hint);

    signal_hide().connect([this] { signal_preview_stop_.emit(); });

    add_button("Close", Gtk::ResponseType::CLOSE);
}

} // namespace mk3
