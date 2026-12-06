// main_window.cpp - layout: header bar with menus, device replica left,
// control editor right.
#include "main_window.hpp"
#include "../device/mk3.hpp"
#include "../model/layout.hpp"
#include "../model/led_state.hpp"

namespace mk3 {

main_window::main_window(config& cfg)
    : Gtk::ApplicationWindow(), cfg_(cfg)
{
    set_title("mk3-gui");
    set_default_size(1150, 730);

    auto* header = Gtk::make_managed<Gtk::HeaderBar>();
    auto* settings_btn = Gtk::make_managed<Gtk::Button>("Settings");
    settings_btn->signal_clicked().connect([this] { signal_open_settings_.emit(); });
    header->pack_start(*settings_btn);
    auto* ss_btn = Gtk::make_managed<Gtk::Button>("Screensaver");
    ss_btn->signal_clicked().connect([this] { signal_open_screensaver_.emit(); });
    header->pack_start(*ss_btn);
    auto* quit_btn = Gtk::make_managed<Gtk::Button>("Quit");
    quit_btn->signal_clicked().connect([this] { signal_quit_.emit(); });
    header->pack_end(*quit_btn);
    auto* save_btn = Gtk::make_managed<Gtk::Button>("Save");
    save_btn->set_tooltip_text("Save all settings to ~/.config/mk3-gui/config.json");
    save_btn->signal_clicked().connect([this] { signal_save_.emit(); });
    header->pack_end(*save_btn);
    set_titlebar(*header);

    auto* paned = Gtk::make_managed<Gtk::Paned>(Gtk::Orientation::HORIZONTAL);
    paned->set_start_child(device_);
    paned->set_end_child(editor_);
    paned_ = paned;
    set_child(*paned);
    editor_.set_visible(false);  // hidden until a control is selected

    // remember the sidebar width whenever the user drags the sash
    paned_->property_position().signal_changed().connect([this] {
            if (applying_sidebar_size_ || !paned_ || !editor_.get_visible())
                return;
            sidebar_width_ = get_width() - paned_->get_position();
        });

    device_.signal_selected().connect([this](int idx) {
        editor_.show_control(idx, cfg_);
        if (idx >= 0) {
            editor_.set_visible(true);
            int w = get_width();
            int sw = sidebar_width_ > 0 ? sidebar_width_ : w / 5;
            applying_sidebar_size_ = true;
            paned_->set_position(std::max(1, w - sw));
            applying_sidebar_size_ = false;
        } else {
            editor_.set_visible(false);
        }
    });
    // LED view updates come from the app tick (driver-reported state); the
    // editor only pushes config changes.
}

// GTK overrides a paned position set before the first allocation, which left
// the sidebar at zero width; apply the default once the window has actually
// been allocated. The position is measured from the start (device) child, so
// the end (sidebar) child gets width - width/5 = 1/5 of the window.
void main_window::size_allocate_vfunc(int width, int height, int baseline)
{
    Gtk::ApplicationWindow::size_allocate_vfunc(width, height, baseline);
    if (!sidebar_defaulted_ && paned_) {
        sidebar_defaulted_ = true;
        applying_sidebar_size_ = true;
        paned_->set_position(width - width / 5);
        applying_sidebar_size_ = false;
    }
}

void main_window::refresh_led_view(const led_state& leds)
{
    std::vector<int> colors(control_count, -1);
    for (size_t i = 0; i < control_count; i++) {
        const auto& c = control_table[i];
        if (c.led_slot >= 0)
            colors[i] = leds.r80[c.led_slot];
        else if (c.k == kind::pad) {
            // find this pad's slot in 0x81
            for (int slot = 0; slot < PAD_COUNT; slot++)
                if (pad_led_slot_order[slot] == c.aux) {
                    colors[i] = leds.r81[PAD_LED_BASE + slot];
                    break;
                }
        }
    }
    device_.set_led_colors(colors);
    std::vector<int> strip(STRIP_LED_COUNT);
    for (int i = 0; i < STRIP_LED_COUNT; i++)
        strip[i] = leds.r81[i];
    device_.set_strip_led_colors(strip);
    device_.set_nav_led_colors({leds.r80[58], leds.r80[59], leds.r80[60], leds.r80[61]});
}

} // namespace mk3
