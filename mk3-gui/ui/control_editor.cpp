// control_editor.cpp - edit note/CC, channel, LED colors of one control.
#include "control_editor.hpp"
#include "../device/mk3.hpp"
#include "../model/layout.hpp"

namespace mk3 {

static void add_palette_entries(Gtk::ComboBoxText& cb)
{
    cb.append("inherit", "Inherit base");
    struct { const char* n; uint8_t v; } entries[] = {
        {"red", COLOR_RED}, {"orange", COLOR_ORANGE}, {"amber", COLOR_AMBER},
        {"yellow", COLOR_YELLOW}, {"lime", COLOR_LIME}, {"green", COLOR_GREEN},
        {"spring", COLOR_SPRING}, {"turquoise", COLOR_TURQ}, {"sky", COLOR_SKY},
        {"blue", COLOR_BLUE}, {"purple", COLOR_PURPLE}, {"magenta", COLOR_MAGENTA},
        {"pink", COLOR_PINK}, {"rose", COLOR_ROSE}, {"white", COLOR_WHITE},
        {"off", COLOR_OFF},
    };
    for (auto& e : entries)
        cb.append(std::to_string(e.v), e.n);
}

control_editor::control_editor()
    : Gtk::Box(Gtk::Orientation::VERTICAL, 6)
{
    set_margin(12);
    set_size_request(220, -1);

    title_.set_text("No control selected");
    title_.set_xalign(0);
    append(title_);

    auto add_row = [&](const char* label, Gtk::Widget& w) -> Gtk::Widget* {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* l = Gtk::make_managed<Gtk::Label>(label);
        l->set_xalign(0);
        l->set_size_request(90, -1);
        row->append(*l);
        row->append(w);
        append(*row);
        return row;
    };

    note_cc_.set_range(-1, 127);
    note_cc_.set_increments(1, 4);
    add_row("Note/CC", note_cc_);

    channel_.set_range(-1, 15);
    channel_.set_increments(1, 1);
    add_row("Channel (-1=global)", channel_);

    midi_enabled_.set_label("MIDI output");
    midi_enabled_.set_tooltip_text(
        "When off, the control emits no MIDI: assign it as a desktop keyboard "
        "shortcut instead (the driver still emits its evdev key event)");
    midi_row_ = add_row("", midi_enabled_);
    midi_enabled_.signal_toggled().connect([this] { on_spin_changed(); });

    add_palette_entries(led_color_);
    led_color_row_ = add_row("LED color", led_color_);

    add_palette_entries(led_press_color_);
    led_press_row_ = add_row("Press LED color", led_press_color_);

    const char* nav_names[4] = {"Nav LED up", "Nav LED left", "Nav LED right", "Nav LED down"};
    for (int d = 0; d < 4; d++) {
        add_palette_entries(nav_led_[d]);
        nav_led_row_[d] = add_row(nav_names[d], nav_led_[d]);
        nav_led_[d].signal_changed().connect([this] { on_spin_changed(); });
    }

    add_palette_entries(strip_led_left_);
    strip_led_left_row_ = add_row("Strip LED left", strip_led_left_);
    add_palette_entries(strip_led_right_);
    strip_led_right_row_ = add_row("Strip LED right", strip_led_right_);
    strip_led_left_.signal_changed().connect([this] { on_spin_changed(); });
    strip_led_right_.signal_changed().connect([this] { on_spin_changed(); });

    note_cc_.signal_value_changed().connect([this] { on_spin_changed(); });
    channel_.signal_value_changed().connect([this] { on_spin_changed(); });
    led_color_.signal_changed().connect([this] { on_spin_changed(); });
    led_press_color_.signal_changed().connect([this] { on_spin_changed(); });
}

// Combo id is either "inherit" or the numeric palette index as a string.
static int parse_palette_id(const Glib::ustring& id)
{
    if (id.empty() || id == "inherit")
        return -1;
    try {
        return std::stoi(id.raw());
    } catch (...) {
        return -1;
    }
}

void control_editor::on_spin_changed()
{
    if (updating_ || !cfg_ || index_ < 0)
        return;
    auto& c = control_table[index_];
    auto& cc = cfg_->ctrl(c.name);
    cc.note_or_cc = (int)note_cc_.get_value();
    cc.channel = (int)channel_.get_value();
    cc.midi_enabled = midi_enabled_.get_active();
    if (fixed_led_color(c.name) < 0) {
        cc.led_color = parse_palette_id(led_color_.get_active_id());
        cc.led_press_color = parse_palette_id(led_press_color_.get_active_id());
    }
    if (c.k == kind::encoder) {
        for (int d = 0; d < 4; d++)
            cc.led_dir[d] = parse_palette_id(nav_led_[d].get_active_id());
    }
    if (c.k == kind::strip) {
        cfg_->strip_led_left = parse_palette_id(strip_led_left_.get_active_id());
        cfg_->strip_led_right = parse_palette_id(strip_led_right_.get_active_id());
    }
    signal_changed_.emit();
}

void control_editor::show_control(int index, config& cfg)
{
    updating_ = true;
    index_ = index;
    cfg_ = &cfg;
    if (index < 0) {
        title_.set_text("No control selected");
        updating_ = false;
        return;
    }
    const auto& c = control_table[index];
    title_.set_text(std::string("Control: ") + c.name);
    const control_cfg* cc = const_cast<const config*>(&cfg)->ctrl(c.name);
    int def = config::default_note_or_cc(c);
    note_cc_.set_value(cc && cc->note_or_cc >= 0 ? cc->note_or_cc : def);
    channel_.set_value(cc && cc->channel >= 0 ? cc->channel : -1);
    midi_enabled_.set_active(!cc || cc->midi_enabled);
    // fixed-LED buttons: hide the LED controls entirely
    bool led_fixed = fixed_led_color(c.name) >= 0;
    bool is_encoder = c.k == kind::encoder;
    bool is_strip = c.k == kind::strip;
    led_color_row_->set_visible(!led_fixed && !is_encoder && !is_strip);
    led_press_row_->set_visible(!led_fixed && !is_encoder && !is_strip);
    led_color_.set_active_id(cc && cc->led_color >= 0
                                 ? std::to_string(cc->led_color) : "inherit");
    led_press_color_.set_active_id(cc && cc->led_press_color >= 0
                                       ? std::to_string(cc->led_press_color) : "inherit");
    for (int d = 0; d < 4; d++) {
        nav_led_row_[d]->set_visible(is_encoder);
        nav_led_[d].set_active_id(cc && cc->led_dir[d] >= 0
                                      ? std::to_string(cc->led_dir[d]) : "inherit");
    }
    strip_led_left_row_->set_visible(is_strip);
    strip_led_right_row_->set_visible(is_strip);
    strip_led_left_.set_active_id(cfg.strip_led_left >= 0
                                      ? std::to_string(cfg.strip_led_left) : "inherit");
    strip_led_right_.set_active_id(cfg.strip_led_right >= 0
                                       ? std::to_string(cfg.strip_led_right) : "inherit");
    updating_ = false;
}

} // namespace mk3
