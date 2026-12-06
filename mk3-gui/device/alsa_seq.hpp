// alsa_seq.hpp - ALSA sequencer client for mk3-gui (C++ port of mk3_seq).
// One client ("mk3-gui"), named ports. A "source" port carries device->host
// events; a "sink" port receives host events.
#pragma once

#include <cstdint>
#include <cstddef>
#include <functional>
#include <vector>
#include <poll.h>
#include <alsa/asoundlib.h>

namespace mk3 {

enum class msg_type {
    noteon, noteoff, polyat, cc, chanat, pitchbend, pgm, sysex,
};

// Typed message. noteon/noteoff/polyat: a=note b=velocity/pressure.
// cc: a=controller b=value. chanat: a=pressure. pitchbend: a=-8192..8191.
// pgm: a=program. sysex: ext/ext_len carry the raw bytes.
struct msg {
    msg_type type = msg_type::cc;
    uint8_t  channel = 0;
    uint16_t a = 0;
    uint16_t b = 0;
};

struct seq_event {
    int port = 0;
    msg m{};
    const uint8_t* ext = nullptr;   // valid only during the callback
    size_t ext_len = 0;
};

class alsa_seq {
public:
    alsa_seq() = default;
    ~alsa_seq();
    alsa_seq(const alsa_seq&) = delete;
    alsa_seq& operator=(const alsa_seq&) = delete;

    bool open(const char* client_name = "mk3-gui");
    void close();
    bool is_open() const { return seq_ != nullptr; }
    snd_seq_t* handle() { return seq_; }

    // Create ports; returns the port id or -1.
    int port_source(const char* name);
    int port_sink(const char* name);

    // Find a client by name, or -1 (system-wide query).
    int client_id_by_name(const char* name);

    // client id that actually owns port_name (names can collide)
    int client_with_port(const char* client_name, const char* port_name);
    // Find a port by name on a client, or -1.
    int port_id_by_name(int client, const char* name);
    // Subscribe my port to events from src_client:src_port (for IC feeds).
    bool connect_from(int my_port, int src_client, int src_port);

    bool send(int port, const msg& m);
    bool send_sysex(int port, const uint8_t* bytes, size_t len);

    // Copy this client's input poll fds into `fds`; returns count.
    int poll_fds(struct pollfd* fds, int max);

    using callback = std::function<void(const seq_event& ev)>;
    // Drain pending input events; returns number processed.
    int read(const callback& cb);

private:
    snd_seq_t* seq_ = nullptr;
    struct pollfd pollfds_[4];
    int pollfd_count_ = 0;
};

} // namespace mk3
