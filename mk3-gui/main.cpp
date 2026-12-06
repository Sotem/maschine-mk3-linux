// main.cpp - mk3-gui: Maschine MK3 GTK4 configuration app over the mk3
// kernel driver.
//
// The kernel module (mk3-driver/) owns the hardware: HID decode -> kernel
// ALSA sequencer ports, EXT/Ctrl USB-MIDI cables, LED rendering, evdev.
// The GUI persists config.json, pushes the configuration to the driver over
// sysfs, mirrors the driver-reported LED state in the device replica, runs
// the idle screensaver as frames through the driver's LED override, and
// feeds the vendor-compatible IC-event socket from the driver's Ctrl port.
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <gtkmm.h>

#include "device/alsa_seq.hpp"
#include "device/mk3.hpp"
#include "driver/driver_iface.hpp"
#include "midi/mapper.hpp"
#include "model/config.hpp"
#include "model/layout.hpp"
#include "model/led_state.hpp"
#include "screensaver/engine.hpp"
#include "ui/global_settings.hpp"
#include "ui/main_window.hpp"
#include "ui/screensaver_settings.hpp"
#include "ui/tray_icon.hpp"

using namespace mk3;

static const char* IC_SOCKET_PATH = "/tmp/mk3_ic_events";
static constexpr int IC_MAX_CLIENTS = 8;
static constexpr int POLL_MS = 10;       // main poll tick
static constexpr int SS_MS = 10;         // screensaver poll; frame rate gated
                                         // by config screensaver_fps in ss_tick

static std::atomic<bool> g_run{true};
static void on_signal(int) { g_run = false; }

class app : public Gtk::Application {
public:
    app()
        : Gtk::Application("org.sotem.mk3-gui"), ss_(cfg_)
    {}

protected:
    void on_activate() override
    {
        win_ = Gtk::make_managed<main_window>(cfg_);
        add_window(*win_);

        // config
        cfg_.load(config::default_path());

        // push to the driver; a failed write means the running module
        // rejected the blob (e.g. stale module from before a layout change) —
        // say so instead of silently keeping the old velocity curve
        auto push_cfg = [this] {
            if (!drv_.push_config(cfg_))
                fprintf(stderr, "mk3-gui: driver rejected the config push "
                                "(reload the mk3 module and retry)\n");
        };

        // driver
        if (!drv_.available()) {
            auto* d = Gtk::make_managed<Gtk::MessageDialog>(
                *win_,
                "mk3 kernel driver not found.\n\nIs the mk3 module loaded and "
                "the Maschine MK3 connected?\n(Look for /sys/class/misc/mk3/)",
                false, Gtk::MessageType::ERROR, Gtk::ButtonsType::OK, true);
            d->signal_response().connect([this](int) { quit(); });
            d->show();
            return;
        }
        push_cfg();
        ss_.set_config(cfg_);

        // LED replica from the driver-resolved state
        led_state leds;
        if (drv_.read_led_state(leds)) {
            last_leds_ = leds;
            win_->refresh_led_view(leds);
        }

        // IC-event socket: a user-space seq client subscribed to the
        // driver's Ctrl Out port re-broadcasts its traffic as IC events
        if (seq_.open("mk3-gui")) {
            ic_port_ = seq_.port_sink("IC In");
            int drv_client = seq_.client_with_port("Maschine MK3", "MK3 Ctrl Out");
            int ctrl_out = drv_client >= 0
                ? seq_.port_id_by_name(drv_client, "MK3 Ctrl Out") : -1;
            if (ic_port_ >= 0 && ctrl_out >= 0)
                seq_.connect_from(ic_port_, drv_client, ctrl_out);
            setup_ic_socket();
        }

        // tray
        tray_.init();
        tray_.signal_show().connect([this] { win_->present(); });
        tray_.signal_quit().connect([this] { quit(); });
        win_->signal_hide().connect([this] { /* stays in tray */ });

        // dialogs
        win_->signal_open_settings().connect([this, push_cfg] {
            auto* d = Gtk::make_managed<global_settings_dialog>(*win_, cfg_);
            d->signal_saved().connect([this, push_cfg] {
                const std::string path = config::default_path();
                if (!cfg_.save(path))
                    fprintf(stderr, "mk3-gui: failed to save settings to %s\n",
                            path.c_str());
                push_cfg();
                ss_.set_config(cfg_);
            });
            d->signal_response().connect([d](int) { d->hide(); });
            d->show();
        });
        win_->signal_open_screensaver().connect([this, push_cfg] {
            auto* d = Gtk::make_managed<screensaver_settings_dialog>(*win_, cfg_);
            d->signal_preview_start().connect([this] { ss_.start_preview(); });
            d->signal_preview_stop().connect([this] {
                ss_.stop_preview();
            });
            d->signal_changed().connect([this, push_cfg] {
                ss_.set_config(cfg_);
                push_cfg();
            });
            d->signal_response().connect([d](int) { d->hide(); });
            d->show();
        });
        // Save button: persist config.json and push it to the driver
        win_->signal_save().connect([this, push_cfg] {
            const std::string path = config::default_path();
            if (cfg_.save(path))
                fprintf(stderr, "mk3-gui: settings saved to %s\n", path.c_str());
            else
                fprintf(stderr, "mk3-gui: failed to save settings to %s\n",
                        path.c_str());
            push_cfg();
        });
        win_->signal_quit().connect([this] { quit(); });

        win_->present();

        // live edits reach the driver immediately
        win_->editor().signal_changed().connect([this, push_cfg] { push_cfg(); });

        // main loop timers
        Glib::signal_timeout().connect(sigc::mem_fun(*this, &app::poll_tick), POLL_MS);
        Glib::signal_timeout().connect(sigc::mem_fun(*this, &app::ss_tick), SS_MS);
    }

private:
    // ---------------- config / driver ----------------
    config cfg_;
    driver_iface drv_;
    main_window* win_ = nullptr;
    tray_icon tray_;
    screensaver_engine ss_;
    led_state last_leds_{};
    bool override_on_ = false;
    std::chrono::steady_clock::time_point last_ss_frame_{};
    long last_idle_seen_ = -1;

    // ---------------- IC event socket ----------------
    alsa_seq seq_;
    int ic_port_ = -1;
    int ic_listen_ = -1;
    int ic_clients_[IC_MAX_CLIENTS] = {0};
    int ic_count_ = 0;

    void setup_ic_socket()
    {
        struct sockaddr_un sa{};
        sa.sun_family = AF_UNIX;
        unlink(IC_SOCKET_PATH);
        int s = socket(AF_UNIX, SOCK_STREAM, 0);
        if (s < 0) return;
        strncpy(sa.sun_path, IC_SOCKET_PATH, sizeof sa.sun_path - 1);
        if (bind(s, (struct sockaddr*)&sa, sizeof sa) == 0)
            listen(s, 4);
        else { close(s); s = -1; }
        ic_listen_ = s;
    }

    void ic_broadcast(const uint8_t* midi, size_t len)
    {
        ic_event ev{};
        ev.type = IC_TYPE_CTRL_MIDI;
        ev.count = 1;
        ev.length = (uint16_t)len;
        memcpy(ev.payload, midi, len);
        size_t wire = sizeof ev - sizeof ev.payload + len;
        for (int i = 0; i < ic_count_; i++) {
            // best effort: a failed client is pruned on its next read
            ssize_t n = write(ic_clients_[i], &ev, wire);
            (void)n;
        }
    }

    // seq event on the IC sink port: re-broadcast raw MIDI as IC events
    void on_seq_event(const seq_event& e)
    {
        if (e.port != ic_port_)
            return;
        uint8_t bytes[512];
        size_t len = 0;
        const msg& m = e.m;
        switch (m.type) {
        case msg_type::noteon:
            bytes[len++] = 0x90 | (m.channel & 0xF);
            bytes[len++] = (uint8_t)m.a; bytes[len++] = (uint8_t)m.b;
            break;
        case msg_type::noteoff:
            bytes[len++] = 0x80 | (m.channel & 0xF);
            bytes[len++] = (uint8_t)m.a; bytes[len++] = 0;
            break;
        case msg_type::cc:
            bytes[len++] = 0xB0 | (m.channel & 0xF);
            bytes[len++] = (uint8_t)m.a; bytes[len++] = (uint8_t)m.b;
            break;
        case msg_type::chanat:
            bytes[len++] = 0xD0 | (m.channel & 0xF);
            bytes[len++] = (uint8_t)m.a;
            break;
        case msg_type::pgm:
            bytes[len++] = 0xC0 | (m.channel & 0xF);
            bytes[len++] = (uint8_t)m.a;
            break;
        default: return;
        }
        ic_broadcast(bytes, len);
    }

    // ---------------- main loop ----------------
    bool poll_tick()
    {
        if (!g_run) { quit(); return false; }

        struct pollfd pfds[4 + IC_MAX_CLIENTS + 1];
        int n = 0;
        struct pollfd sfds[4];
        int seq_count = seq_.is_open() ? seq_.poll_fds(sfds, 4) : 0;
        int seq_base = n;
        for (int i = 0; i < seq_count; i++) pfds[n++] = sfds[i];
        int ic_listen_idx = -1;
        if (ic_listen_ >= 0) {
            ic_listen_idx = n;
            pfds[n].fd = ic_listen_;
            pfds[n].events = POLLIN;
            n++;
        }
        int ic_client_base = n;
        for (int i = 0; i < ic_count_; i++) {
            pfds[n].fd = ic_clients_[i];
            pfds[n].events = POLLIN | POLLHUP;
            n++;
        }

        int rc = poll(pfds, (nfds_t)n, 0);
        if (rc > 0) {
                for (int i = 0; i < seq_count; i++)
                if (pfds[seq_base + i].revents & POLLIN)
                    seq_.read([this](const seq_event& e) { on_seq_event(e); });
            if (ic_listen_idx >= 0 && (pfds[ic_listen_idx].revents & POLLIN)) {
                int c = accept(ic_listen_, nullptr, nullptr);
                if (c >= 0) {
                    if (ic_count_ < IC_MAX_CLIENTS)
                        ic_clients_[ic_count_++] = c;
                    else
                        close(c);
                }
            }
            for (int i = ic_count_ - 1; i >= 0; i--) {
                if (pfds[ic_client_base + i].revents & (POLLIN | POLLHUP)) {
                    char tmp[64];
                    if (read(ic_clients_[i], tmp, sizeof tmp) <= 0) {
                        close(ic_clients_[i]);
                        ic_clients_[i] = ic_clients_[--ic_count_];
                    }
                }
            }
        }

        // mirror the driver LED state in the replica; fresh input also
        // ends a running screensaver/preview
        led_state leds;
        if (drv_.read_led_state(leds)) {
            if (memcmp(leds.r80.data(), last_leds_.r80.data(),
                       sizeof leds.r80) != 0 ||
                memcmp(leds.r81.data(), last_leds_.r81.data(),
                       sizeof leds.r81) != 0) {
                last_leds_ = leds;
                win_->refresh_led_view(leds);
            }
        }
        long idle = drv_.idle_ms();
        if (idle >= 0 && idle < 200 && (last_idle_seen_ < 0 || last_idle_seen_ >= 200))
            ss_.notify_input();   // fresh input: leave preview/screensaver
        last_idle_seen_ = idle;
        return true;
    }

    bool ss_tick()
    {
        // render at the configured frame rate (1-60 fps)
        int fps = cfg_.screensaver_fps;
        if (fps < 1) fps = 1;
        else if (fps > 60) fps = 60;
        auto now = std::chrono::steady_clock::now();
        if (now - last_ss_frame_ < std::chrono::milliseconds(1000 / fps))
            return true;
        last_ss_frame_ = now;

        led_state frame;
        long idle = drv_.idle_ms();
        if (ss_.tick(frame, idle)) {
            if (!override_on_) {
                drv_.set_override(true);
                override_on_ = true;
            }
            drv_.write_frame(frame);
        } else if (override_on_) {
            // screensaver just deactivated: release the LEDs back to the
            // config-rendered state
            drv_.set_override(false);
            override_on_ = false;
            led_state leds;
            if (drv_.read_led_state(leds)) {
                last_leds_ = leds;
                win_->refresh_led_view(leds);
            }
        }
        return true;
    }

    void on_shutdown() override
    {
        if (override_on_)
            drv_.set_override(false);
        if (ic_listen_ >= 0) {
            for (int i = 0; i < ic_count_; i++) close(ic_clients_[i]);
            close(ic_listen_);
            unlink(IC_SOCKET_PATH);
        }
        Gtk::Application::on_shutdown();
    }
};

int main(int argc, char** argv)
{
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    /* IC clients may disconnect anytime; EPIPE is handled by pruning */
    signal(SIGPIPE, SIG_IGN);
    auto a = Glib::make_refptr_for_instance<app>(new app());
    return a->run(argc, argv);
}
