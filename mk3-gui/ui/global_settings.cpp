// global_settings.cpp - global settings popup.
#include "global_settings.hpp"

namespace mk3 {

global_settings_dialog::global_settings_dialog(Gtk::Window& parent, config& cfg)
    : Gtk::Dialog("Global settings", parent, true), cfg_(cfg)
{
    set_default_size(360, -1);
    auto* box = get_content_area();
    box->set_margin(12);
    box->set_spacing(10);

    auto add_row = [&](const char* label, Gtk::Widget& w) {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        auto* l = Gtk::make_managed<Gtk::Label>(label);
        l->set_xalign(0);
        l->set_size_request(140, -1);
        row->append(*l);
        row->append(w);
        box->append(*row);
    };

    channel_.set_range(0, 15);
    channel_.set_increments(1, 1);
    channel_.set_value(cfg.global_channel);
    channel_.set_tooltip_text("Global MIDI channel (0-15 = channels 1-16)");
    add_row("Global channel", channel_);

    curve_.set_curve(cfg.curve_p1x, cfg.curve_p1y, cfg.curve_p2x, cfg.curve_p2y);
    curve_.set_tooltip_text("Velocity/pressure curve: drag the handles. Above the "
                            "diagonal = soft hits louder (log-like), below = only hard "
                            "hits loud (exp-like). Diagonal = linear. Ctrl+click a "
                            "handle to reset it to the linear default.");
    add_row("Velocity curve", curve_);

    idle_.set_range(1, 120);
    idle_.set_increments(1, 5);
    idle_.set_value(cfg.idle_minutes);
    idle_.set_tooltip_text("Screensaver activates after this many idle minutes");
    add_row("Idle minutes", idle_);

    save_btn_ = add_button("Save", Gtk::ResponseType::APPLY);
    add_button("Close", Gtk::ResponseType::CLOSE);

    save_btn_->signal_clicked().connect([this] {
        cfg_.global_channel = (int)channel_.get_value();
        cfg_.curve_p1x = curve_.p1x();
        cfg_.curve_p1y = curve_.p1y();
        cfg_.curve_p2x = curve_.p2x();
        cfg_.curve_p2y = curve_.p2y();
        cfg_.idle_minutes = (int)idle_.get_value();
        signal_saved_.emit();
    });
}

} // namespace mk3
