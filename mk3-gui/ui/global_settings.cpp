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

    gamma_.set_range(0.2, 4.0);
    gamma_.set_value(cfg.velocity_gamma);
    gamma_.set_digits(2);
    gamma_.set_tooltip_text("Velocity/pressure curve: <1 log, 1 linear, >1 exp");
    add_row("Velocity curve", gamma_);

    idle_.set_range(1, 120);
    idle_.set_increments(1, 5);
    idle_.set_value(cfg.idle_minutes);
    idle_.set_tooltip_text("Screensaver activates after this many idle minutes");
    add_row("Idle minutes", idle_);

    save_btn_ = add_button("Save", Gtk::ResponseType::APPLY);
    add_button("Close", Gtk::ResponseType::CLOSE);

    save_btn_->signal_clicked().connect([this] {
        cfg_.global_channel = (int)channel_.get_value();
        cfg_.velocity_gamma = gamma_.get_value();
        cfg_.idle_minutes = (int)idle_.get_value();
        signal_saved_.emit();
    });
}

} // namespace mk3
